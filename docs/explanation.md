# pluginkit 设计解释

本文解释 pluginkit 为什么长成现在这样，以及这些选择对 SDK 使用者意味着什么。

## 1. 设计哲学

### 1.1 宿主只依赖一个库

pluginkit 不引入 JSON 库、XML 库、日志框架或 ROS 运行时。宿主只需要链接 `pluginkit::pluginkit`。

对使用者的影响：

- 安装和部署边界清晰。
- 不要求用户先安装 ROS、ament、tinyxml2 或 `nlohmann/json`。
- POSIX 上仍依赖系统 `libdl`，由 CMake 通过 `CMAKE_DL_LIBS` 以 `PUBLIC` 方式链接传播。

代价：

- JSON 解析器是只读 DOM，不支持流式解析和序列化优化。
- 清单格式由自己维护，兼容性靠 `schema_version` 控制。

### 1.2 声明式发现，命令式创建

插件通过 `*.plugin.json` 声明“库里有什么”，宿主通过 `ClassLoader<T>` 按查找名创建实例。宿主代码不需要硬编码动态库路径或工厂类型。

对使用者的影响：

- 插件包可以独立安装，宿主只依赖基类接口和清单。
- 新增插件通常不需要改宿主代码。
- 查找名是稳定契约；C++ 类型名是实现细节。

代价：

- 清单与注册宏必须保持一致。
- 清单解析发生在 `ClassLoader` 构造期，坏清单会直接抛异常。

### 1.3 跨 DSO 正确性优先

插件系统的难点不在“加载动态库”，而在“卸载后不悬垂、跨 DLL 类型识别不误判”。pluginkit 把跨 DSO 安全放在接口便利性之前。

对使用者的影响：

- 插件库必须隐藏普通符号，只导出固定 C 符号。
- 插件与宿主需要一致的 CRT、标准库实现和布局相关编译选项。
- 错误信息会明确给出类型名和参数签名差异。

代价：

- ABI 在 v0.1 不承诺稳定。
- 编译器不同的 `typeid(T).name()` 字符串不可跨编译器比较。

### 1.4 显式优于隐式

以下行为都是显式的：

- 注册表访问函数由固定符号 `pluginkit_get_meta_object_registry` 暴露。
- 宿主内建插件用 `library.path = ""` 声明。
- 插件依赖只写入清单，由宿主决定是否按顺序加载。
- 裸指针创建使用 `createUnmanagedInstance`，不走自动引用计数 deleter。
- 库卸载需要显式调用 `unloadLibraryForClass`，或由智能指针 deleter 触发。

对使用者的影响：

- 没有隐藏的加载顺序承诺。
- 没有隐式单例语义。
- 生命周期问题可以在代码位置上看出来。

代价：

- 宿主需要理解引用计数和 deleter 的作用。
- 依赖插件不会自动加载。

### 1.5 RAII 与可预测生命周期

`SharedLibrary` 用 RAII 管理 OS 句柄。`createSharedInstance` 与 `createUniqueInstance` 返回的智能指针带有 `PluginDeleter`，销毁实例后自动减少库引用计数。

对使用者的影响：

- 常见场景下不需要手写 `unloadLibraryForClass`。
- 库在最后一个实例销毁前不会被卸载。
- 创建失败时引用计数会回滚，不会留下半加载状态。

代价：

- `createUnmanagedInstance` 的正确性完全由调用方承担。
- 同一 `ClassLoader` 内的实例共享引用计数；不同 `ClassLoader` 实例各自持有独立的 `MultiLibraryClassLoader`，不会自动共享计数。

### 1.6 错误必须可诊断

异常按阶段分层：

| 阶段 | 异常 |
|---|---|
| JSON 语法 | `JsonParseException`，带行列号 |
| JSON 访问 | `JsonTypeException` |
| 清单格式 | `ManifestFormatException`，带字段路径 |
| 查找名 | `PluginNotFoundException` |
| 库加载/路径解析/符号 | `LibraryLoadException`，带 OS 错误或已尝试路径 |
| 实例创建 | `CreateClassException`，带类型与签名差异 |

对使用者的影响：

- 日志和异常文本足以定位大多数部署问题。
- CLI `pluginkit_list_plugins` 可以在不启动宿主的情况下检查清单。

代价：

- API 的错误路径以异常为主，不使用返回码。

## 2. 架构图

### 2.1 分层架构

```mermaid
flowchart TB
    Host[宿主应用] --> CL[ClassLoader&lt;T&gt;]
    CL --> Locator[ManifestLocator<br/>清单发现]
    CL --> Manifest[PluginManifest<br/>清单解析]
    CL --> MLC[MultiLibraryClassLoader<br/>库引用计数与工厂查询]
    MLC --> SL[SharedLibrary<br/>dlopen / LoadLibraryEx]
    MLC --> Acc[注册表访问函数<br/>pluginkit_get_meta_object_registry]
    Acc --> Reg[MetaObjectRegistry<br/>每库工厂表]
    Reg --> Meta[MetaObject<br/>类型擦除工厂]
    MLC --> Log[Logger<br/>可注入日志]
    CL --> JSON[pluginkit::json<br/>只读 DOM]
    Manifest --> JSON
```

### 2.2 从发现到销毁的时序

```mermaid
sequenceDiagram
    participant H as 宿主
    participant CL as ClassLoader&lt;T&gt;
    participant LM as ManifestLocator / PluginManifest
    participant ML as MultiLibraryClassLoader
    participant SL as SharedLibrary
    participant RG as MetaObjectRegistry
    participant MO as MetaObject

    H->>CL: 构造(base_class, manifest_paths, options)
    CL->>LM: findManifests + fromFile
    LM-->>CL: PluginDesc[]
    CL->>CL: 按 base_class 过滤并建立查找名映射

    H->>CL: createSharedInstance(name, args...)
    CL->>ML: loadLibrary(absolute_path)
    ML->>SL: 打开库
    ML->>SL: loadSymbol(固定 C 符号)
    SL-->>ML: accessor
    ML->>RG: all()
    RG-->>ML: 工厂裸指针快照
    ML-->>CL: 库已加载
    CL->>MO: createRaw(tuple)
    MO-->>CL: T*
    CL-->>H: shared_ptr&lt;T&gt; with PluginDeleter

    H->>H: shared_ptr 析构
    H->>ML: PluginDeleter 调用 unloadLibrary
    ML->>ML: 引用计数 -1，归零则卸载
```

### 2.3 每库独立注册表

```mermaid
flowchart LR
    subgraph LibA[插件库 A]
        RA[getLocalRegistry<br/>函数内静态 / 隐藏可见性]
        FA[MetaObject 静态实例]
        EA[导出 C 符号<br/>pluginkit_get_meta_object_registry]
        FA --> RA
        EA --> RA
    end

    subgraph LibB[插件库 B]
        RB[getLocalRegistry<br/>函数内静态 / 隐藏可见性]
        FB[MetaObject 静态实例]
        EB[导出 C 符号<br/>pluginkit_get_meta_object_registry]
        FB --> RB
        EB --> RB
    end

    ML[MultiLibraryClassLoader] -->|dlsym / GetProcAddress| EA
    ML -->|dlsym / GetProcAddress| EB
```

每个 DSO 的注册表只包含自己的工厂。加载器通过相同符号名从不同库取回各自的访问函数。

### 2.4 清单发现与过滤

```mermaid
flowchart LR
    E[显式路径] --> D[绝对路径去重]
    O[Options.search_paths] --> D
    V[PLUGINKIT_PLUGIN_PATH] --> D
    F[默认目录<br/>exe 目录 / ../share/pluginkit / cwd] --> D
    D --> P[PluginManifest::fromFile]
    P --> S[过滤 base_class]
    S --> M[查找名 → PluginDesc 映射]
```

### 2.5 库引用计数状态

```mermaid
stateDiagram-v2
    [*] --> Unloaded
    Unloaded --> Loaded: loadLibrary / create*
    Loaded --> Loaded: 再次 loadLibrary，ref_count++
    Loaded --> Loaded: unloadLibrary，ref_count-- 且 > 0
    Loaded --> Unloaded: unloadLibrary，ref_count == 0
    Unloaded --> [*]
```

## 3. 为什么不用另一种方案

### 3.1 为什么不用 XML 清单

| 方案 | 不选原因 |
|---|---|
| XML + tinyxml2 | 引入第三方运行时依赖；增加安装与打包负担 |
| 代码内注册清单 | 插件安装后宿主仍需重新编译或改配置 |
| ROS `package.xml` / ament resource index | 绑定 ROS 生态，pluginkit 的目标是完全独立 |

选择 JSON 后，清单只是普通文本文件，能被安装到 `share/pluginkit`，也能被 CLI 独立检查。

### 3.2 为什么不用第三方 JSON 库

| 方案 | 不选原因 |
|---|---|
| `nlohmann/json` | 与“运行时零第三方依赖”目标冲突；编译体积和编译时间增加 |
| RapidJSON | 功能超出清单解析需求；API 与错误模型不匹配 |
| 只解析不建模 | 错误信息不足，清单字段校验无法集中 |

自研解析器只覆盖清单所需的只读 DOM：严格 RFC 8259、BOM/CRLF、深度上限 256、错误行列号。它没有流式 API，也不以序列化性能为目标。

### 3.3 为什么不用跨 DSO 全局注册表

| 方案 | 不选原因 |
|---|---|
| 全局静态 `std::map` | Windows 各 DLL 静态区隔离，注册表会分裂成多份 |
| 宿主集中注册所有工厂 | 插件库失去自描述能力，新增插件需要改宿主 |
| 全局 C 变量保存工厂 | 初始化顺序不确定；卸载后悬垂风险高 |

当前方案是“每库注册表 + 固定 C 符号访问函数”。加载器在库打开后收集工厂快照，卸载前先清空快照再 `dlclose`。

### 3.4 为什么不用 `type_info` 指针比较

| 方案 | 不选原因 |
|---|---|
| `typeid(T) == factory.typeid()` | 跨 DSO 的 `type_info` 对象不保证是同一个对象，Windows DLL 尤其明显 |
| 只比较清单里的基类名字符串 | 清单字符串与宿主实际模板参数可能不一致 |
| 只比较工厂的派生类名 | 无法发现基类接口不匹配 |

当前做法是双层校验：

1. 注册侧用 `typeid(B).name()` 记录基类身份。
2. 创建时用宿主的 `typeid(T).name()` 与工厂记录做字符串比较。
3. 同时比较构造参数签名，签名由 `typeid(Args).name()` 拼接而成。

### 3.5 为什么不用纯编译期参数校验

原方案计划在宿主侧使用 `std::is_constructible_v<T, Args...>` 约束 `createSharedInstance`。

问题在于 `T` 通常是抽象基类，`std::is_constructible_v<T, Args...>` 恒为 `false`，会把合法插件也拒绝掉。

当前方案：

- 注册侧 `static_assert(std::is_constructible_v<C, Args...>)` 检查派生类是否可由声明参数构造。
- 创建侧运行时比较基类签名与构造参数签名。
- 不匹配抛 `CreateClassException`。

### 3.6 为什么不用全量导出符号

| 方案 | 不选原因 |
|---|---|
| Windows `WINDOWS_EXPORT_ALL_SYMBOLS ON` | 暴露内部类与模板实例，链接边界失控 |
| POSIX `RTLD_GLOBAL` | 插件符号进入宿主全局空间，容易造成 symbol interposition |
| 默认可见性 | 不同插件库的同名静态工厂和注册表可能冲突 |

当前设置：

- 库与插件目标使用 `CXX_VISIBILITY_PRESET hidden`。
- `PLUGINKIT_PUBLIC` 标记库公开 API。
- `PLUGINKIT_PLUGIN_EXPORT` 只导出注册表访问函数。
- POSIX 加载使用 `RTLD_LAZY | RTLD_LOCAL`。

### 3.7 为什么不用自动依赖加载

`plugins[].dependencies` 只提供元数据查询接口 `getClassDependencies()`，不触发加载。

不选自动拓扑加载的原因：

- 依赖关系可能是环。
- 插件加载顺序会影响静态初始化，隐式排序难以调试。
- 宿主可能希望只加载部分插件。
- 依赖声明可能只是文档信息，不一定是运行时硬依赖。

宿主可以读取依赖后自行决定加载顺序。

### 3.8 为什么宿主内建插件要显式声明

宿主内建插件通过 `library.path = ""` 声明。

不选“自动扫描可执行文件内所有注册插件”的原因：

- 可执行文件中的注册表可能包含测试插件、条件编译插件或私有插件。
- 清单需要明确列出对外的查找名和基类。
- 加载器需要知道何时使用 `loadGlobalSymbol` 而不是打开动态库。

显式空路径让“进程内插件”和“动态库插件”在同一套清单模型中统一。

### 3.9 为什么不用硬编码日志框架

| 方案 | 不选原因 |
|---|---|
| 直接写 `printf` / `stderr` | SDK 使用者无法接入自己的日志系统 |
| 依赖 spdlog / console_bridge | 增加第三方依赖 |
| 全局宏替换日志调用 | 破坏 ABI 与可维护性 |

当前方案提供 `pluginkit::Logger` 接口和 `setLogger()`。默认实现写 stderr；宿主可以在启动时注入自有实现。`detail::log` 吞掉日志实现抛出的异常，避免日志失败影响插件运行。

### 3.10 为什么不做热重载

热重载意味着在进程仍可能持有插件对象时替换动态库。这与以下设计直接冲突：

- 插件库卸载后，工厂快照失效。
- 静态 `MetaObject` 随库一起消亡。
- `shared_ptr` deleter 持有的是库路径与多库管理器引用，不是库内容版本。
- 插件实例可能跨线程存活。

v1 明确不支持热重载。需要更新插件时，应停止相关实例、卸载库，再重新启动加载流程。

### 3.11 为什么不做单例插件语义

`ClassLoader<T>` 每次 `create*Instance` 都创建新实例。它没有“同一查找名只允许一个实例”的约束。

原因：

- 单例会让生命周期归属变得模糊。
- 多线程下的构造与销毁顺序难以定义。
- 宿主可能确实需要多个独立实例。

需要单例时，由宿主在自己的应用层约束。

### 3.12 为什么不做 IPC 或脚本语言插件

pluginkit 的边界是“进程内 C++ 动态插件”。

- IPC 会引入协议、序列化、进程生命周期管理，问题域完全不同。
- 脚本插件需要虚拟机、绑定层和异常转换机制。
- 这两类能力都会破坏“链接一个库即可使用”的目标。

## 4. 关键实现决策

### 4.1 工厂是静态对象，注册表只存裸指针

`MetaObject` 在插件库中以静态对象存在，构造时自注册。注册表只保存裸指针，不拥有工厂。

这样设计的结果：

- 工厂生命周期与动态库一致。
- 不需要在库卸载阶段执行复杂的反注册。
- 避免静态析构顺序问题。
- 加载器必须保证工厂指针只在库加载期间使用。

### 4.2 注册表访问函数必须是 C 符号

固定符号名 `pluginkit_get_meta_object_registry` 不依赖 C++ 名字改编，跨编译器和动态库边界更稳定。

`register_macro.hpp` 自动提供该函数，并使用锚点强制发射，避免 inline 函数未被 `odr-use` 时被优化掉。

### 4.3 模板实现分离

`ClassLoader<T>` 的声明在 `class_loader.hpp`，实现在 `class_loader_imp.hpp`，后者由前者末尾包含。

原因：

- `ClassLoader<T>` 是模板，定义必须对使用方可见。
- 分离文件能让公开头文件保持可读。
- 两套文件仍属于同一公共 API 面。

### 4.4 查询与修改使用不同锁

`ClassLoader<T>` 与 `MultiLibraryClassLoader` 使用 `std::shared_mutex`：

- 查询接口持共享锁。
- 创建、加载、卸载、刷新持独占锁。

这让多个宿主线程可以并发查询，同时保证创建和卸载不会竞争。

当前测试集未覆盖并发场景；线程安全来自实现结构，不来自压力测试保证。

### 4.5 CLI 与 SDK 共享同一套发现逻辑

`pluginkit_list_plugins` 直接使用 `ManifestLocator`、`PluginManifest` 和 `detail::resolveLibraryPath`。

它不重新实现“扫描目录”和“解析清单”的规则，因此工具看到的结果与宿主基本一致。

## 5. 对 SDK 使用者的实际影响

### 5.1 需要稳定的东西

- 基类接口头文件。
- 清单中的查找名。
- 清单中的 `type` 与 `base_class_type` 字符串。
- 注册宏声明的构造参数类型。
- 插件与宿主一致的编译与运行库配置。

### 5.2 不需要稳定的东西

- 动态库的具体文件名，只要清单能解析到。
- 清单所在目录，只要出现在搜索路径中。
- `ClassLoader` 实例数量，只要各自管理好自己的实例生命周期。
- 日志实现，只要实现 `pluginkit::Logger`。

### 5.3 常见误用对应的设计约束

| 误用 | 设计约束 |
|---|---|
| 插件库没隐藏符号 | POSIX 下每库注册表可能不独立 |
| 清单基类名写错 | 创建时 `CreateClassException` |
| 构造参数与注册宏不一致 | 创建时签名校验失败 |
| Windows CRT 混用 | 跨边界 new/delete 可能崩溃 |
| 裸指针对象晚于库卸载销毁 | 悬垂指针 |
| 依赖插件期望自动加载 | `dependencies` 仅为元数据 |
| 期望运行时替换 DLL | v1 不支持热重载 |

## 6. 边界与代价

| 边界 | 原因 | 使用者应对 |
|---|---|---|
| v0.1 不承诺 ABI 稳定 | 类型名字符串依赖编译器实现 | 插件与宿主配套构建 |
| JSON DOM 只读 | 清单解析是唯一目标 | 需要生成 JSON 时使用其他工具 |
| 无热重载 | 静态工厂与库生命周期绑定 | 卸载后重新创建加载器 |
| 依赖不自动加载 | 避免隐式顺序和环 | 宿主按元数据自行排序 |
| POSIX 需要 `libdl` | 动态加载依赖系统 API | 通过 CMake 目标传播链接 |
| 并发测试未覆盖 | 当前测试集聚焦功能正确性 | 高并发场景自行压测 |
| 类型名依赖编译器签名 | `fullTypeName<T>()` 使用编译器扩展 | 宿主与插件使用同一工具链 |

## 7. 与其他文档的关系

| 文档 | 用途 |
|---|---|
| `README.md` | 项目总览与快速开始 |
| `docs/tutorial.md` | 新手从头跟做 |
| `docs/how-to.md` | 面向有基础用户的操作步骤 |
| `docs/reference.md` | API、参数、返回值、异常与错误码 |
| `docs/design.md` | 原始设计说明书与里程碑 |
| `docs/explanation.md` | 本文：设计哲学、架构图与方案取舍 |
