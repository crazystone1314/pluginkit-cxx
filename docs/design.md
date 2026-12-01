# pluginkit 设计文档

> 版本：v0.1（草案）| 状态：待评审 | 日期：2026-12-01

## 1. 项目概述

### 1.1 背景与目标

pluginkit 是一个通用的 C++ 动态插件库，功能定位类似 ROS 生态的 pluginlib，但完全独立于 ROS：

| 目标 | 说明 |
|---|---|
| JSON 清单 | 用 JSON 文件保存插件库信息，替代 pluginlib 的 XML 清单 |
| 通用性 | 不依赖 ROS，可用于任意 C++ 应用 |
| 运行时零依赖 | JSON 解析器与跨平台动态库加载全部自研 |
| 核心能力对齐 | 按查找名发现插件、类型安全实例化、库引用计数加载/卸载 |

### 1.2 非目标

| 项目 | 说明 |
|---|---|
| 热重载 | 不做文件变化检测与运行时库替换；加载后只能显式卸载 |
| 单例插件语义 | v1 不提供 pluginlib 的 unavailable 类约束，由使用者自行约束 |
| 进程间通信 | 纯进程内插件机制 |
| 脚本语言插件 | 仅 C++ |

### 1.3 设计原则

| 原则 | 落地方式 |
|---|---|
| 运行时零依赖 | 自研 JSON 解析器 + 自研动态库加载层，不依赖 class_loader/nlohmann-json |
| 类型安全 | 注册侧 static_assert；创建时基类 typeid 名与构造参数签名运行时双校验（抽象基类无法用 is_constructible 做编译期校验，设计修正见 §6.5） |
| RAII | SharedLibrary 封装句柄；shared/unique 指针自定义 deleter 自动管理引用计数 |
| 线程安全 | 注册表与库管理器用 std::shared_mutex 保护 |
| 跨平台 | Windows/Linux/macOS，平台差异封装在基础层 |

### 1.4 许可证

MIT。架构思想参考 pluginlib / class_loader（BSD-3-Clause），为独立从零实现，无代码复制。

## 2. 总体架构

### 2.1 分层结构

| 层 | 职责 | 对应组件 |
|---|---|---|
| 应用层 | 类型安全创建实例/查询 | ClassLoader\<T\> |
| 注册管理层 | 多库管理、引用计数、库路径解析 | MultiLibraryClassLoader |
| 清单层 | JSON 清单解析、发现、插件描述 | PluginManifest / ManifestLocator / PluginDesc |
| 工厂层 | 类型擦除的类工厂 | MetaObject / MetaObjectRegistry / 注册表导出函数 |
| 基础层 | 跨平台动态库加载、JSON 解析、日志 | SharedLibrary / pluginkit::json / Logger |

### 2.2 核心数据流

插件从发现到实例化的完整流程：

1. `ClassLoader<T>` 构造 → `ManifestLocator` 按搜索顺序收集 `*.plugin.json` 文件
2. `PluginManifest` 解析 JSON → 生成 `PluginDesc` 列表
3. 按 `base_class` 过滤 → 建立 `lookup_name → PluginDesc` 映射（`classes_available_`）
4. `createXxxInstance(lookup_name, args...)` → 查描述 → 若库未加载则先加载 → 通过注册表访问函数收集工厂 → 查 `(base_class, derived_class)` 工厂 → 校验后创建实例
5. 实例销毁（自定义 deleter）→ 库引用计数减一 → 归零自动卸载

### 2.3 关键设计决策记录

| 决策 | 结论 | 理由 |
|---|---|---|
| 注册表方案 | 每库静态注册表 + 导出访问函数 | 规避 Windows 各 DSO 静态区符号隔离导致跨 DSO 全局注册表分裂 |
| 基类匹配 | typeid 名字符串比较 | Windows 下各 DLL 的 type_info 独立，指针比较不可靠 |
| 构建体系 | CMake（>= 3.20） | 统一构建、打包、安装、CTest、find_package 导出 |
| 测试框架 | GoogleTest（FetchContent） | 仅测试期依赖，不进入库运行时依赖 |

## 3. JSON 插件清单规范

### 3.1 文件与命名

| 约定 | 内容 |
|---|---|
| 扩展名 | `*.plugin.json` |
| 编码 | UTF-8 |
| 数量 | 一个清单描述一个库及其中的全部插件类 |
| 位置 | 安装到 `share/pluginkit/`，或由搜索路径发现 |

### 3.2 Schema 示例

```json
{
  "schema_version": 1,
  "library": {
    "path": "my_plugins",
    "name": "my_plugins",
    "version": "1.0.0"
  },
  "plugins": [
    {
      "name": "my_pkg/foo",
      "type": "my_ns::Foo",
      "base_class_type": "base_ns::Base",
      "description": "这是一个示例插件",
      "dependencies": ["other_plugin"]
    },
    {
      "name": "my_pkg/foo_with_ctor",
      "type": "my_ns::FooWithCtor",
      "base_class_type": "base_ns::BaseWithCtor",
      "description": "带构造参数的插件"
    }
  ]
}
```

### 3.3 字段约定

| 字段 | 层级 | 必填 | 类型 | 说明 |
|---|---|---|---|---|
| schema_version | 根 | 是 | int | 清单格式版本，当前为 1 |
| library.path | 根 | 是 | string | 库路径，见 3.4 语义 |
| library.name | 根 | 否 | string | 库逻辑名，缺省取 path 文件名部分 |
| library.version | 根 | 否 | string | 库版本号 |
| plugins[].name | 库 | 是 | string | 查找名，支持 `命名空间/名字` 形式 |
| plugins[].type | 库 | 是 | string | 派生类全限定名（C++ 标识符） |
| plugins[].base_class_type | 库 | 是 | string | 基类全限定名（C++ 标识符） |
| plugins[].description | 库 | 否 | string | 描述文本 |
| plugins[].dependencies | 库 | 否 | string[] | 依赖的其他插件查找名 |

### 3.4 library.path 语义

| 取值 | 语义 |
|---|---|
| 相对名（如 `my_plugins`） | 按平台自动补前缀后缀（Linux `libmy_plugins.so`、Windows `my_plugins.dll`、macOS `libmy_plugins.dylib`），在候选目录中解析 |
| 绝对路径 | 直接使用 |
| 空字符串 `""` | 宿主内建插件：插件注册在宿主进程内，不加载任何动态库（见 6.4） |

### 3.5 dependencies 语义

- 仅作为**元数据**声明并暴露查询接口（`getClassDependencies`），**不自动拓扑加载**
- 宿主应用可自行读取依赖信息实现加载顺序控制

### 3.6 发现与搜索顺序

1. 构造函数显式传入的清单路径（文件直接加入；目录则扫描其中 `*.plugin.json`，非递归）
2. 环境变量 `PLUGINKIT_PLUGIN_PATH`（Windows 用 `;`、POSIX 用 `:` 分隔的目录列表）
3. 默认目录：可执行文件所在目录（Windows `GetModuleFileNameW` / Linux `/proc/self/exe` 解析）、当前工作目录、`<prefix>/share/pluginkit`
4. 调用 `refreshDeclaredClasses()` 可随时重新扫描

同查找名插件若在多个清单出现：**后者覆盖前者**，并输出告警日志。

### 3.7 解析错误处理

| 错误场景 | 行为 |
|---|---|
| schema_version 不等于 1 | 抛 `ManifestFormatException`，拒绝加载该清单 |
| 缺必填字段 / 类型不符 | 抛 `ManifestFormatException`，携带字段路径 |
| 插件名与 `type`/`base_class_type` 非合法 C++ 标识符 | 抛 `ManifestFormatException` |
| JSON 语法错误 | 抛 `JsonParseException`，携带行列号 |
| 同一清单内查找名重复 | 抛 `ManifestFormatException` |

## 4. 自研 JSON 解析器设计

### 4.1 范围与定位

- 文件：`include/pluginkit/json.hpp` + `src/json.cpp`（约 600~800 行）
- DOM 风格解析器，覆盖清单所需子集，**不支持**流式解析与序列化优化
- 严格 JSON（RFC 8259）语法；容忍 UTF-8 BOM 与 CRLF 换行

### 4.2 类型与 API

| 类型 | 内部表示 |
|---|---|
| null | std::monostate |
| bool | bool |
| number | int64_t / uint64_t / double（溢出回退 double） |
| string | std::string（UTF-8） |
| array | std::vector\<Value\>（保持插入序） |
| object | std::map\<std::string, Value\>（按键排序） |

```cpp
namespace pluginkit::json {

class Value {
public:
  enum class Type { Null, Bool, Int, UInt, Double, String, Array, Object };

  Type type() const noexcept;
  bool is_null() / is_bool() / is_integer() / is_double() / is_string()
       / is_array() / is_object() 的系列函数;
  bool as_bool() const;                      // 类型不符抛 JsonTypeException
  int64_t as_int64() const;
  uint64_t as_uint64() const;
  double as_double() const;
  const std::string& as_string() const;
  const Value& at(const std::string& key) const;   // 缺键抛 JsonTypeException
  const Value& at(size_t index) const;
  const Value& operator[](const std::string& key) const;  // 缺键返回 null
  const Value& operator[](size_t index) const;
  bool contains(const std::string& key) const noexcept;
  size_t size() const noexcept;              // array 元素数 / object 键数
  // 遍历：array 提供 begin/end；object 提供 items() 返回 pair 迭代器
  std::string dump() const;                  // 调试输出
};

Value parse(const std::string& text);        // 失败抛 JsonParseException

}  // namespace pluginkit::json
```

### 4.3 错误报告

- `JsonParseException` 携带：行号、列号、错误描述、出错行内容与指示符（如 `   "name": [1,,]` 下方 `                 ^`）
- 支持场景：未闭合结构、非法转义、多余逗号、数字格式错误、顶层多值等

### 4.4 实现要点

| 要点 | 方案 |
|---|---|
| 字符串解析 | 完整转义集 `\" \\ \/ \b \f \n \r \t` 与 `\uXXXX`（含 UTF-16 代理对合成 UTF-8） |
| 数字解析 | 先按整数路径解析（int64/uint64 溢出时回退 double），小数点/指数走 strtod |
| 深度限制 | 递归下降，最大嵌套深度 256，超出抛异常防栈溢出 |
| 空白 | 空格、制表、CR、LF |

### 4.5 测试覆盖

合法用例：空对象/数组、嵌套、全类型、转义与代理对、边界数字（int64 极值、1e308、0.1）、BOM/CRLF。
非法用例：未闭合、非法转义、多余逗号、深度超限、顶层多值、错误行列号断言。

## 5. 动态库加载层设计

### 5.1 SharedLibrary

```cpp
class SharedLibrary {
public:
  explicit SharedLibrary(std::filesystem::path path);  // 失败抛 LibraryLoadException
  ~SharedLibrary();                                     // dlclose / FreeLibrary
  SharedLibrary(SharedLibrary&&) noexcept;
  SharedLibrary& operator=(SharedLibrary&&) noexcept;
  SharedLibrary(const SharedLibrary&) = delete;

  void* loadSymbol(const std::string& name) const;      // 失败抛 LibraryLoadException
  const std::filesystem::path& path() const noexcept;
private:
  void* handle_;   // POSIX void*；Windows HMODULE
};
```

| 平台 | 加载 | 符号查找 | 卸载 |
|---|---|---|---|
| POSIX | dlopen(path, RTLD_LAZY \| RTLD_LOCAL) | dlsym | dlclose |
| Windows | LoadLibraryExW（UTF-8 路径转宽字符） | GetProcAddress | FreeLibrary |

- `RTLD_LOCAL` 保证插件库符号不进入宿主全局符号空间，避免 symbol interposition
- 失败异常携带 `dlerror()` / `GetLastError()` 原文

### 5.2 MultiLibraryClassLoader

```cpp
class MultiLibraryClassLoader {
public:
  void loadLibrary(const std::string& absolute_path);   // 已加载则引用计数 +1
  int  unloadLibrary(const std::string& absolute_path); // -1，归零时卸载，返回剩余计数
  bool isLibraryLoaded(const std::string& absolute_path) const;
  std::vector<std::string> getRegisteredLibraries() const;

  // 工厂查询（仅对已加载库有效）
  impl::AbstractMetaObjectBase* getMetaObject(const std::string& base_class,
                                              const std::string& derived_class) const;
  std::vector<impl::AbstractMetaObjectBase*> getAllMetaObjectsForLibrary(
                                              const std::string& absolute_path) const;
private:
  struct LibraryEntry {
    SharedLibrary library;                                   // 动态库句柄
    int ref_count = 0;                                       // 引用计数
    std::vector<impl::AbstractMetaObjectBase*> factories;    // 工厂快照（裸指针）
  };
  std::map<std::string, LibraryEntry> libraries_;
  mutable std::shared_mutex mutex_;
};
```

| 要点 | 说明 |
|---|---|
| 引用计数 | 所有 ClassLoader 实例共享计数，计数归零才 dlclose |
| 工厂快照 | 加载时通过注册表访问函数收集裸指针存入 `factories`；卸载前**先清空快照再卸载**，防止悬垂 |
| 线程安全 | 读写操作分别持 `std::shared_mutex` 读锁/写锁 |
| 加载失败 | 抛 `LibraryLoadException`，不残留半加载状态 |

### 5.3 库路径解析

给定清单中的 `library.path` 与清单文件所在目录：

1. 若为绝对路径 → 直接使用
2. 若为相对名 → 依次在候选目录中尝试（清单所在目录 → 当前工作目录 → 可执行文件目录 → `<exe_dir>/../lib`、`<exe_dir>/../bin`，兼容安装布局）：
   - Windows：`<name>.dll`、`<name>`（含 lib 前缀的组合）
   - Linux：`lib<name>.so`
   - macOS：`lib<name>.dylib`
3. 全部失败 → 抛 `LibraryLoadException`，附已尝试的完整路径列表

## 6. 插件工厂注册机制

### 6.1 总体机制：每库注册表 + 导出访问函数

区别于 class_loader 的跨 DSO 全局注册表（该方案在 Windows 下各 DLL 静态区隔离，会导致注册表分裂），pluginkit 采用：

```
插件库内部：函数内静态 MetaObjectRegistry（首次工厂构造时初始化）
库导出：extern "C" pluginkit_get_meta_object_registry() 返回该注册表引用
加载器：dlsym/GetProcAddress 取访问函数 → 收集工厂裸指针 → 存入 LibraryEntry
```

好处：

| 优点 | 说明 |
|---|---|
| 初始化顺序确定 | 注册表是函数内静态（magic static），首个工厂构造时惰性初始化 |
| 无跨 DSO 注册表 | 每个库的注册表完全私有，仅通过固定名 C 函数暴露 |
| 卸载安全 | 工厂随库卸载自然消亡；加载器仅在库已加载时引用工厂 |

### 6.2 MetaObject 类型体系

```cpp
namespace pluginkit::impl {

// 非模板基类：注册表存储类型，全部类型信息用字符串携带（跨 DSO 安全）
class AbstractMetaObjectBase {
public:
  AbstractMetaObjectBase(std::string derived_class, std::string base_class);
  virtual ~AbstractMetaObjectBase() = default;

  const std::string& derivedClassName() const noexcept;
  const std::string& baseClassName() const noexcept;
  // 基类的 typeid 名（如 "N8base_ns4BaseE"），跨 DSO 字符串比对用
  const std::string& typeidBaseClassName() const noexcept;
  // 构造参数签名：各参数 typeid 名拼接，运行时校验用
  const std::string& ctorArgsSignature() const noexcept;

  // 类型擦除创建入口：args 指向 std::tuple<Args...> 的地址
  virtual void* createRaw(void* args_tuple) = 0;
};

template<class C, class B, class... Args>
class MetaObject final : public AbstractMetaObjectBase {
public:
  MetaObject()
  : AbstractMetaObjectBase(fullTypeName<C>(), fullTypeName<B>()) {
    static_assert(std::is_constructible_v<C, Args...>,
                  "插件类必须可用注册时声明的参数构造");
    getLocalRegistry().add(this);   // 自注册进本库注册表（裸指针）
  }
  void* createRaw(void* args_tuple) override {
    auto& args = *static_cast<std::tuple<Args...>*>(args_tuple);
    return std::apply([](auto&&... a) {
      return static_cast<B*>(new C(std::forward<decltype(a)>(a)...));
    }, args);
  }
};

// 每库注册表：键 (base_class, derived_class)，值为工厂裸指针
class MetaObjectRegistry {
public:
  void add(AbstractMetaObjectBase* factory);
  AbstractMetaObjectBase* find(const std::string& base_class,
                               const std::string& derived_class) const;
private:
  std::map<std::pair<std::string, std::string>, AbstractMetaObjectBase*> factories_;
  mutable std::shared_mutex mutex_;
};

MetaObjectRegistry& getLocalRegistry();   // 函数内静态

}  // namespace pluginkit::impl
```

| 设计点 | 说明 |
|---|---|
| 所有权 | 工厂是插件库内静态对象；注册表只存裸指针；工厂析构为空操作，随库卸载整体消亡，无静态析构顺序问题 |
| 注册表实例隔离 | `getLocalRegistry()` 为隐藏可见性的内联函数，各 DSO 独立实例化：Windows 各 DLL 天然隔离，POSIX 依赖 `-fvisibility=hidden`/`-fvisibility-inlines-hidden`（插件构建须保持一致） |
| 派生类名获取 | `fullTypeName<C>()` 用 `__PRETTY_FUNCTION__`/`__FUNCSIG__` 编译器扩展提取（MSVC/GCC/Clang 均支持），与清单 `type` 字段一致 |
| 基类 typeid 名 | `typeid(B).name()`，加载时与宿主 `typeid(T).name()` 字符串比对 |

### 6.3 注册宏 API

注册宏在插件源码中展开，自动生成静态工厂与导出访问函数：

```cpp
// 默认构造的插件
#define PLUGINKIT_EXPORT_CLASS(Derived, Base)

// 带构造参数的插件：ArgsTuple 形如 (Arg1Type, Arg2Type)
#define PLUGINKIT_EXPORT_CLASS_WITH_ARGS(Derived, Base, (ArgsTuple))

// 一个派生类注册为多个基类接口：Bases 形如 (Base1, Base2, ...)
#define PLUGINKIT_EXPORT_CLASS_MULTI_BASE(Derived, (Bases))

// 每个使用注册宏的库自动生成：
extern "C" PLUGINKIT_PLUGIN_EXPORT const pluginkit::impl::MetaObjectRegistry&
pluginkit_get_meta_object_registry() noexcept;
```

展开形态（示意）：

```cpp
// PLUGINKIT_EXPORT_CLASS(my_ns::Foo, base_ns::Base) 展开为：
namespace {
::pluginkit::impl::MetaObject<my_ns::Foo, base_ns::Base>
  pluginkit_meta_object_foo_42;   // 静态对象，库加载时构造并自注册
}
```

### 6.4 宿主内建插件

- 清单 `library.path` 为空串时，视为宿主内建插件
- 宿主源码同样使用 `PLUGINKIT_EXPORT_CLASS` 注册，访问函数链接进可执行文件
- 访问函数发射机制：`register_macro.hpp` 以隐藏内联函数 + 强制引用锚点发射，同一 DSO 内多份定义由 inline（MSVC COMDAT）/ weak（GCC/Clang）合并，不冲突
- **宿主导出要求**：宿主可执行文件必须导出注册表访问函数符号——POSIX 需链接 `-rdynamic`（CMake：`set_target_properties(host PROPERTIES ENABLE_EXPORTS ON)`）；Windows 下 `__declspec(dllexport)` 自动写入可执行文件导出表
- 加载器解析方式：

| 平台 | 方式 |
|---|---|
| POSIX | `dlsym(RTLD_DEFAULT, "pluginkit_get_meta_object_registry")` |
| Windows | `GetModuleHandle(nullptr)` + `GetProcAddress` |

### 6.5 类型安全

| 校验 | 时机 | 手段 |
|---|---|---|
| 插件类可用声明参数构造 | 编译期 | static_assert（is_constructible_v） |
| 基类匹配 | 运行时 | `typeid(T).name()` 与工厂 `typeidBaseClassName()` 字符串比对 |
| 构造参数匹配 | 运行时 | 调用侧 `typeid(Args).name()` 拼接签名与工厂 `ctorArgsSignature()` 比对 |

设计修正：原计划用 C++20 requires 概念（`is_constructible_v<T, Args...>`）在宿主侧做编译期校验，但基类 T 通常为抽象类，`is_constructible_v` 恒为 false，该约束不可行；改为注册侧 static_assert + 创建时 typeid/签名双运行时校验，失败抛 CreateClassException。

任一校验失败抛 `CreateClassException`，避免跨 DSO 的未定义行为。

## 7. 跨 DSO ABI 正确性契约

以下约束是插件系统能正确工作的前提，文档与头文件注释双重明确：

| 契约 | 说明 |
|---|---|
| RTTI 不用指针比较 | 跨 DSO 的 type_info 对象独立（尤其 Windows），一律用 typeid 名字符串比对 |
| CRT/运行库一致 | Windows 上插件与宿主必须使用一致 CRT（/MD 或 /MT），否则跨边界 new/delete 崩溃；三平台均要求一致的 C++ 标准库实现 |
| 编译选项一致 | 结构体布局相关选项（如对齐、RTTI 开关）插件与宿主保持一致 |
| 对象生命周期 | createSharedInstance/createUniqueInstance 通过自定义 deleter 自动管理引用计数，库不会被提前卸载；createUnmanagedInstance 返回裸指针，调用方必须保证对象在 unloadLibraryForClass 之前销毁，否则悬垂 |
| 异常不跨边界 | 插件构造函数抛出的异常在 createRaw 调用点捕获并包装为 CreateClassException（携 what 原文），不向插件库外传播未知类型 |
| 基类虚接口 | 插件基类须有虚析构函数；基类头文件由插件与宿主共享同一份 |

## 8. ClassLoader\<T\> 高层 API

```cpp
namespace pluginkit {

template<class T>
class ClassLoader {
public:
  using SharedPtr = std::shared_ptr<T>;
  using UniquePtr = std::unique_ptr<T, detail::PluginDeleter>;

  struct Options {
    std::vector<std::filesystem::path> search_paths{};  // 额外搜索目录
  };

  ClassLoader(std::string base_class,
              std::vector<std::filesystem::path> manifest_paths = {},
              Options options = {});                     // 构造即扫描清单

  // ---- 实例创建（构造参数运行时校验：typeid 基类名 + 参数签名）----
  template<typename... Args>
  SharedPtr createSharedInstance(const std::string& lookup_name, Args&&... args);

  template<typename... Args>
  UniquePtr createUniqueInstance(const std::string& lookup_name, Args&&... args);

  template<typename... Args>
  T* createUnmanagedInstance(const std::string& lookup_name, Args&&... args);

  // ---- 查询 ----
  std::vector<std::string> getDeclaredClasses() const;
  std::string getClassDescription(const std::string& lookup_name) const;
  std::string getClassType(const std::string& lookup_name) const;
  std::string getBaseClassType() const;
  std::string getClassLibraryPath(const std::string& lookup_name) const;
  std::string getPluginManifestPath(const std::string& lookup_name) const;
  std::vector<std::string> getClassDependencies(const std::string& lookup_name) const;
  bool isClassAvailable(const std::string& lookup_name) const;
  bool isClassLoaded(const std::string& lookup_name) const;
  std::vector<std::string> getRegisteredLibraries() const;

  // ---- 库生命周期 ----
  void loadLibraryForClass(const std::string& lookup_name);
  int unloadLibraryForClass(const std::string& lookup_name);   // 返回剩余引用数
  void refreshDeclaredClasses();

private:
  std::string base_class_;
  std::vector<PluginDesc> classes_available_;          // 查找名 → 描述
  std::shared_ptr<MultiLibraryClassLoader> loader_;    // 可跨实例共享
  mutable std::shared_mutex mutex_;
};

}  // namespace pluginkit
```

### 8.1 接口语义表

| 接口 | 语义 | 主要异常 |
|---|---|---|
| 构造函数 | 扫描清单、过滤基类、建立查找名映射；不加载任何库 | ManifestFormatException / JsonParseException |
| createSharedInstance | 隐式 loadLibraryForClass；deleter 自动减计数 | PluginNotFoundException / LibraryLoadException / CreateClassException |
| createUniqueInstance | 同上，返回 unique_ptr 带自定义 deleter | 同上 |
| createUnmanagedInstance | 裸指针，调用方负责销毁并保证销毁先于卸载 | 同上 |
| getDeclaredClasses | 返回全部查找名（按字典序） | 无 |
| isClassAvailable | 查找名存在即 true（不尝试加载） | 无 |
| isClassLoaded | 查找名对应库是否已加载 | PluginNotFoundException |
| loadLibraryForClass | 加载对应库，引用计数 +1（幂等） | LibraryLoadException |
| unloadLibraryForClass | 计数 -1，归零卸载；返回剩余计数 | LibraryUnloadException |
| refreshDeclaredClasses | 重新扫描清单，重建映射 | ManifestFormatException |

### 8.2 线程安全

- ClassLoader 的查询与创建接口持共享锁，刷新持独占锁
- MultiLibraryClassLoader 独立加锁，支持多个 ClassLoader 实例并发操作同一批库

## 9. 异常体系

所有异常继承自 `std::runtime_error`：

```cpp
class PluginkitException : public std::runtime_error;       // 基类
class JsonParseException : public PluginkitException;       // 含行列号
class JsonTypeException : public PluginkitException;        // JSON 访问错误（类型不符/缺键/越界）
class ManifestFormatException : public PluginkitException;  // 含字段路径
class PluginNotFoundException : public PluginkitException;  // 含查找名
class LibraryLoadException : public PluginkitException;     // 含 OS 错误原文
class LibraryUnloadException : public PluginkitException;
class CreateClassException : public PluginkitException;     // 含类型校验细节
```

| 异常 | 触发场景 |
|---|---|
| JsonParseException | 清单 JSON 语法错误 |
| JsonTypeException | JSON 值访问错误：类型不符、缺少键、数组越界 |
| ManifestFormatException | schema_version 不符、缺字段、类型不符、标识符非法、重名 |
| PluginNotFoundException | 查找名不在声明列表 |
| LibraryLoadException | 库文件不存在、依赖缺失、注册表访问函数缺失、符号加载失败 |
| LibraryUnloadException | 库未加载时卸载、dlclose 失败 |
| CreateClassException | 基类 typeid 不匹配、构造参数签名不匹配、插件构造函数抛出异常 |

## 10. 日志与诊断

### 10.1 注入式 Logger

```cpp
enum class LogLevel { Debug, Info, Warn, Error };

class Logger {
public:
  virtual ~Logger() = default;
  virtual void log(LogLevel level, std::string_view message) = 0;
};

void setLogger(std::shared_ptr<Logger> logger);   // 全局注入，nullptr 恢复默认
```

- 默认实现：输出 stderr，格式 `[pluginkit][WARN] message`
- `setLogger` 后库内所有日志（含库加载/卸载、清单扫描、工厂发现）走注入实现
- logger 调用统一经过内部加锁的转发器，保证线程安全

### 10.2 调试开关

- 环境变量 `PLUGINKIT_DEBUG=1` 开启 Debug 级日志：清单扫描路径、候选库路径、工厂收集结果、引用计数变化
- 正常运行时仅输出 Warn/Error

## 11. CMake 集成与打包

### 11.1 本库构建

- 根 `CMakeLists.txt`：`CXX_STANDARD 20`、构建动态库 `pluginkit`、默认隐藏符号（`cmake/pluginkit_hide_library_symbols.cmake`，等效 class_loader 的做法）
- `visibility_control.hpp`：`PLUGINKIT_PUBLIC`（__declspec(dllexport)/visibility("default")）等宏
- `PLUGINKIT_PLUGIN_EXPORT`：插件侧导出注册表访问函数专用宏
- 选项：`PLUGINKIT_BUILD_TESTS`（默认关）、`PLUGINKIT_BUILD_TOOLS`（默认开）

### 11.2 插件工程集成（cmake/pluginkit-extras.cmake）

```cmake
# 插件库场景：安装清单并注册
pluginkit_export_plugin_description_file(<target> <manifest_path>)
# 展开为：install(FILES <manifest> DESTINATION share/pluginkit) 等

# 宿主内建插件场景：仅安装清单（无动态库）
pluginkit_export_in_process_plugin_manifest(<manifest_path>)
```

### 11.3 find_package 支持

- 生成 `pluginkit-config.cmake` 与版本文件，供 `find_package(pluginkit REQUIRED)` 使用
- 导出目标：`pluginkit::pluginkit`（含头文件路径与链接库）

### 11.4 安装布局

| 路径 | 内容 |
|---|---|
| include/pluginkit/ | 全部头文件 |
| lib/（Windows 为 bin/） | pluginkit 动态库 |
| share/pluginkit/ | 插件清单 `*.plugin.json` |
| lib/cmake/pluginkit/ | config 文件与 extras |
| bin/ | pluginkit_list_plugins |

### 11.5 版本与发布

- 语义化版本 `PLUGINKIT_VERSION` 宏；v1 不承诺 ABI 稳定，1.0 后保证
- v1 仅提供 find_package，vcpkg/conan 打包后补
- GitHub Actions 三平台（Windows/Linux/macOS）CI 矩阵列入工程规划

## 12. CLI 工具

`pluginkit_list_plugins`（类似 pluginlib 的 list_plugins）：

```
pluginkit_list_plugins [--verbose] [search_dir...]
```

| 功能 | 说明 |
|---|---|
| 默认输出 | 按清单分组列出：库路径/名称、各插件（查找名、类型、基类、描述、依赖） |
| --verbose | 附加：搜索路径列表、清单绝对路径、库解析结果（解析后的完整路径） |
| search_dir 参数 | 追加到搜索目录，优先级同 3.6 顺序 |
| 返回码 | 0 成功；1 有清单解析失败 |

实现基于本库的 ManifestLocator + PluginManifest，不依赖任何其他组件。

## 13. 使用示例

### 13.1 插件作者视角

```cpp
// base.hpp —— 插件基类（插件与宿主共享）
class Greeter {
public:
  virtual ~Greeter() = default;
  virtual std::string greet() const = 0;
};

// plugin.cpp —— 插件实现
#include "base.hpp"
#include <pluginkit/register_macro.hpp>

class EnglishGreeter : public Greeter {
public:
  std::string greet() const override { return "Hello"; }
};
class LoudGreeter : public Greeter {
public:
  explicit LoudGreeter(std::string suffix) : suffix_(std::move(suffix)) {}
  std::string greet() const override { return "HELLO" + suffix_; }
private:
  std::string suffix_;
};

PLUGINKIT_EXPORT_CLASS(EnglishGreeter, Greeter)
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(LoudGreeter, Greeter, (std::string))
```

```json
// my_plugins.plugin.json
{
  "schema_version": 1,
  "library": { "path": "my_plugins", "version": "1.0.0" },
  "plugins": [
    { "name": "greeter/en", "type": "EnglishGreeter",
      "base_class_type": "Greeter", "description": "English greeter" },
    { "name": "greeter/loud", "type": "LoudGreeter",
      "base_class_type": "Greeter", "description": "Loud greeter" }
  ]
}
```

```cmake
# 插件工程 CMakeLists.txt
find_package(pluginkit REQUIRED)
add_library(my_plugins SHARED plugin.cpp)
target_link_libraries(my_plugins PRIVATE pluginkit::pluginkit)
pluginkit_export_plugin_description_file(my_plugins my_plugins.plugin.json)
```

### 13.2 宿主应用视角

```cpp
#include <pluginkit/class_loader.hpp>

pluginkit::ClassLoader<Greeter> loader("Greeter");   // 自动扫描清单

for (const auto& name : loader.getDeclaredClasses()) {
  std::cout << name << ": " << loader.getClassDescription(name) << "\n";
}

auto g = loader.createSharedInstance("greeter/en");
std::cout << g->greet() << "\n";

auto loud = loader.createSharedInstance("greeter/loud", std::string("!"));
std::cout << loud->greet() << "\n";
// 离开作用域：deleter 自动减引用计数，归零后自动卸载
```

### 13.3 宿主内建插件视角

```cpp
// 可执行文件源码内直接注册
PLUGINKIT_EXPORT_CLASS(EnglishGreeter, Greeter)
```

```json
// in_process.plugin.json —— path 为空串
{
  "schema_version": 1,
  "library": { "path": "" },
  "plugins": [
    { "name": "greeter/en", "type": "EnglishGreeter", "base_class_type": "Greeter" }
  ]
}
```

## 14. 目录结构

```
pluginkit-cxx/
├── CMakeLists.txt
├── LICENSE                          # MIT
├── cmake/
│   ├── pluginkit-extras.cmake
│   ├── pluginkit-config.cmake.in
│   └── pluginkit_hide_library_symbols.cmake
├── include/pluginkit/
│   ├── visibility_control.hpp       # PLUGINKIT_PUBLIC / PLUGINKIT_PLUGIN_EXPORT
│   ├── exceptions.hpp               # 异常体系
│   ├── logger.hpp                   # 注入式 logger
│   ├── json.hpp                     # 自研 JSON 解析器
│   ├── shared_library.hpp           # 跨平台动态库 RAII
│   ├── meta_object.hpp              # AbstractMetaObjectBase / MetaObject
│   ├── meta_object_registry.hpp     # 每库注册表 + 访问函数声明
│   ├── register_macro.hpp           # PLUGINKIT_EXPORT_CLASS 系列宏
│   ├── plugin_desc.hpp              # PluginDesc 描述结构
│   ├── plugin_manifest.hpp          # JSON 清单解析
│   ├── manifest_locator.hpp         # 清单发现
│   ├── multi_library_class_loader.hpp
│   ├── class_loader.hpp
│   └── class_loader_imp.hpp         # 模板实现分离
├── src/
│   ├── json.cpp
│   ├── logger.cpp
│   ├── shared_library.cpp
│   ├── meta_object.cpp
│   ├── plugin_manifest.cpp
│   ├── manifest_locator.cpp
│   ├── multi_library_class_loader.cpp
│   └── class_loader.cpp
├── test/
│   ├── CMakeLists.txt
│   ├── base.hpp                     # 测试基类（Fubar/Named）
│   ├── test_shared_obj.cpp          # 普通动态库（符号查找测试）
│   ├── test_plugins1.cpp            # 插件库（注册宏/带参构造/多基类）
│   ├── plugins2.cpp / plugins3.cpp  # 多库用例（M4）
│   ├── global_plugins.cpp           # 宿主内建插件用例（M4）
│   ├── manifests/*.plugin.json      # 测试清单（M4）
│   ├── json_test.cpp
│   ├── logger_test.cpp
│   ├── shared_library_test.cpp
│   ├── multi_library_class_loader_test.cpp
│   ├── plugin_manifest_test.cpp
│   └── manifest_locator_test.cpp
├── tools/
│   ├── CMakeLists.txt
│   └── list_plugins.cpp
├── examples/
│   ├── CMakeLists.txt               # 独立工程（find_package 演示）
│   ├── greeter/                     # 插件库示例（基类/插件/清单/CMake 导出）
│   └── host/                        # 宿主应用示例
├── cmake/
│   ├── pluginkit-config.cmake.in
│   ├── pluginkit-extras.cmake
│   └── pluginkit_hide_library_symbols.cmake
├── docs/
│   └── design.md                    # 本文档
└── .github/workflows/ci.yaml        # 三平台 CI（M6）
```

## 15. 测试策略

- 框架：GoogleTest（CMake FetchContent 引入，仅测试期依赖）+ CTest 注册
- 测试插件库按真实方式编译为动态库，测试清单放 `test/manifests/`

| 模块 | 测试项 |
|---|---|
| JSON 解析器 | 合法/非法用例、转义与代理对、数字边界、错误行列定位、BOM/CRLF |
| SharedLibrary | 加载/卸载、缺库错误、符号查找失败 |
| 引用计数 | 多次加载计数累加、归零卸载、unload 返回剩余计数、多 ClassLoader 共享计数 |
| 工厂 | 默认构造、带参构造、多基类注册、宿主内建、基类不匹配/参数签名不匹配报错 |
| ClassLoader | 三种创建方式、全部查询接口、错误路径（缺插件/缺库/坏清单/版本不符） |
| 线程安全 | 并发加载同一库、并发创建实例冒烟测试 |
| 日志 | logger 注入生效、PLUGINKIT_DEBUG 输出 |
| CLI | 冒烟：列出测试清单内容与 --verbose 输出 |

## 16. 与 pluginlib/class_loader 对比

| 维度 | pluginlib + class_loader | pluginkit |
|---|---|---|
| 清单格式 | XML（tinyxml2） | JSON（自研解析器） |
| 插件发现 | ament resource index（ROS） | 显式路径 + PLUGINKIT_PLUGIN_PATH + 默认目录扫描 |
| 注册表 | 跨 DSO 全局注册表 | 每库注册表 + 导出访问函数 |
| 依赖 | class_loader、console_bridge、tinyxml2 | 运行时零依赖 |
| C++ 标准 | C++17/20（分发行版） | C++20 |
| 类型约束 | InterfaceTraits 声明构造参数 | 宏声明参数 + 运行时 typeid/签名双校验 |
| 宿主内建插件 | 隐式支持 | 显式支持（空 path 清单） |
| 多基类注册 | 支持（重复注册） | 专用宏显式支持 |
| 插件依赖 | 无 | 元数据声明 + 查询接口 |
| 日志 | console_bridge | 注入式 logger（默认 stderr） |
| CLI | list_plugins（依赖 ament） | pluginkit_list_plugins |

## 17. 后续实现里程碑

| 里程碑 | 内容 | 状态 |
|---|---|---|
| M1 | 工程骨架（CMake + 目录 + LICENSE）+ JSON 解析器 + gtest 单测 | 完成 |
| M2 | SharedLibrary + MultiLibraryClassLoader + Logger | 完成 |
| M3 | MetaObject/注册表/注册宏（含多基类）+ 清单解析与发现 | 完成 |
| M4 | ClassLoader\<T\> 完整 API + 宿主内建支持 + 全量单测 | 完成 |
| M5 | CMake 打包（extras/find_package）+ CLI 工具 + 示例 | 完成 |
| M6 | GitHub Actions 三平台 CI | 完成（工作流已就绪，待托管平台实际运行验证） |
