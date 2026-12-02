# pluginkit API 参考

## 文档约定

| 项 | 内容 |
|---|---|
| 版本 | pluginkit 0.1.0 |
| 命名空间 | `pluginkit`；实现细节位于 `pluginkit::detail`、`pluginkit::impl` |
| 语言标准 | C++20 |
| 错误码 | C++ API 使用异常；命令行工具使用退出码 `0` / `1` |
| 线程安全 | `ClassLoader`、`MultiLibraryClassLoader`、`MetaObjectRegistry`、`Logger` 注入内部加锁 |
| ABI 状态 | v0.1 不承诺 ABI 稳定 |

## 公共头文件

| 头文件 | 内容 |
|---|---|
| `pluginkit/visibility_control.hpp` | 符号可见性宏 |
| `pluginkit/exceptions.hpp` | 异常类型 |
| `pluginkit/logger.hpp` | 日志级别、日志接口与注入函数 |
| `pluginkit/json.hpp` | JSON DOM 与解析器 |
| `pluginkit/shared_library.hpp` | 动态库 RAII 封装 |
| `pluginkit/meta_object.hpp` | 类型擦除工厂与类型名工具 |
| `pluginkit/meta_object_registry.hpp` | 每库工厂注册表 |
| `pluginkit/register_macro.hpp` | 插件注册宏与固定 C 符号 |
| `pluginkit/plugin_desc.hpp` | 插件描述结构 |
| `pluginkit/plugin_manifest.hpp` | 清单解析 |
| `pluginkit/manifest_locator.hpp` | 清单发现 |
| `pluginkit/multi_library_class_loader.hpp` | 多库加载与引用计数 |
| `pluginkit/class_loader.hpp` | 类型安全类加载器 |
| `pluginkit/class_loader_imp.hpp` | `ClassLoader<T>` 模板实现与 deleter |

## 异常与错误码

### `pluginkit::PluginkitException`

- 定义：`class PluginkitException : public std::runtime_error`
- 构造：`explicit PluginkitException(const std::string & message)`
- 参数：`message` 为异常文本。
- 返回值：无。
- 异常：无库定义异常。
- 备注：所有 pluginkit 异常的基类。

### `pluginkit::JsonParseException`

- 定义：`class JsonParseException : public PluginkitException`
- 构造：`JsonParseException(const std::string & message, std::size_t line, std::size_t column)`
- 参数：`line` 为 1 基行号；`column` 为 1 基列号，按字节计。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：JSON 语法错误、重复对象键、孤立 UTF-16 代理、嵌套深度超过 256。

### `JsonParseException::line`

```cpp
std::size_t line() const noexcept;
```

- 参数：无。
- 返回值：错误行号，1 基。
- 异常：无。
- 备注：无。

### `JsonParseException::column`

```cpp
std::size_t column() const noexcept;
```

- 参数：无。
- 返回值：错误列号，1 基，按字节计。
- 异常：无。
- 备注：无。

### `pluginkit::JsonTypeException`

- 定义：`class JsonTypeException : public PluginkitException`
- 构造：`explicit JsonTypeException(const std::string & message)`
- 参数：`message` 为异常文本。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：JSON 类型不符、缺少键、数组越界。

### `pluginkit::ManifestFormatException`

- 定义：`class ManifestFormatException : public PluginkitException`
- 构造：`explicit ManifestFormatException(const std::string & message)`
- 参数：`message` 为异常文本。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：清单 schema 错误、缺字段、类型不符、标识符非法、查找名重复、清单文件读取失败。

### `pluginkit::PluginNotFoundException`

- 定义：`class PluginNotFoundException : public PluginkitException`
- 构造：`explicit PluginNotFoundException(const std::string & message)`
- 参数：`message` 为异常文本，包含查找名。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：查找名未在清单中声明。

### `pluginkit::LibraryLoadException`

- 定义：`class LibraryLoadException : public PluginkitException`
- 构造：`explicit LibraryLoadException(const std::string & message)`
- 参数：`message` 为异常文本，包含 OS 错误或已尝试路径。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：动态库打开失败、符号解析失败、库路径解析失败、宿主内建注册表访问函数缺失。

### `pluginkit::LibraryUnloadException`

- 定义：`class LibraryUnloadException : public PluginkitException`
- 构造：`explicit LibraryUnloadException(const std::string & message)`
- 参数：`message` 为异常文本。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：卸载未加载的库。

### `pluginkit::CreateClassException`

- 定义：`class CreateClassException : public PluginkitException`
- 构造：`explicit CreateClassException(const std::string & message)`
- 参数：`message` 为异常文本。
- 返回值：无。
- 异常：无库定义异常。
- 触发条件：基类不匹配、构造参数签名不匹配、工厂缺失、工厂返回空指针、插件构造函数抛异常。

### 命令行退出码

| 退出码 | 含义 |
|---|---|
| `0` | `--help` 成功；或清单全部解析成功；或未发现清单 |
| `1` | 至少一个清单解析失败 |

## 可见性宏

### `PLUGINKIT_PUBLIC`

- 形式：`PLUGINKIT_PUBLIC`
- 参数：无。
- 效果：Windows 构建库时展开为 `__declspec(dllexport)`，使用方展开为 `__declspec(dllimport)`；GCC/Clang 展开为 `__attribute__((visibility("default")))`。
- 异常：无。
- 备注：定义 `PLUGINKIT_STATIC_DEFINE` 时展开为空。

### `PLUGINKIT_PLUGIN_EXPORT`

- 形式：`PLUGINKIT_PLUGIN_EXPORT`
- 参数：无。
- 效果：插件侧固定 C 符号导出；Windows 展开为 `__declspec(dllexport)`，GCC/Clang 展开为默认可见性。
- 异常：无。
- 备注：定义 `PLUGINKIT_STATIC_DEFINE` 时展开为空。

### `PLUGINKIT_LOCAL`

- 形式：`PLUGINKIT_LOCAL`
- 参数：无。
- 效果：GCC/Clang 展开为 `__attribute__((visibility("hidden")))`；Windows 展开为空。
- 异常：无。
- 备注：用于每 DSO 独立注册表。

### `PLUGINKIT_BUILDING_DLL`

- 形式：编译定义。
- 参数：无。
- 效果：控制 Windows 下 `PLUGINKIT_PUBLIC` 为 dllexport。
- 异常：无。
- 备注：由 pluginkit 目标私有定义。

### `PLUGINKIT_STATIC_DEFINE`

- 形式：编译定义。
- 参数：无。
- 效果：禁用 `PLUGINKIT_PUBLIC` 与 `PLUGINKIT_PLUGIN_EXPORT` 的导入导出修饰。
- 异常：无。
- 备注：静态链接场景使用。

## 日志 API

### `pluginkit::LogLevel`

- 定义：`enum class LogLevel { Debug, Info, Warn, Error };`
- 成员：`Debug`、`Info`、`Warn`、`Error`。
- 备注：`Debug` 受环境变量 `PLUGINKIT_DEBUG=1` 控制。

### `pluginkit::logLevelName`

```cpp
const char * logLevelName(LogLevel level) noexcept;
```

- 参数：`level` 为日志级别。
- 返回值：`"DEBUG"`、`"INFO"`、`"WARN"`、`"ERROR"`；未知值返回 `"UNKNOWN"`。
- 异常：无。
- 备注：无。

### `pluginkit::Logger`

```cpp
class Logger
{
public:
  virtual ~Logger() = default;
  virtual void log(LogLevel level, std::string_view message) = 0;
};
```

- 参数：`log` 的 `level` 为日志级别，`message` 为日志文本。
- 返回值：`log` 无返回值。
- 异常：实现抛出的异常由 `detail::log` 吞掉。
- 备注：宿主可继承并注入。

### `pluginkit::setLogger`

```cpp
void setLogger(std::shared_ptr<Logger> logger);
```

- 参数：`logger` 为日志实现；`nullptr` 恢复默认 stderr 实现。
- 返回值：无。
- 异常：无库定义异常。
- 备注：全局注入，内部加锁。

### `pluginkit::detail::log`

```cpp
void log(LogLevel level, std::string_view message) noexcept;
```

- 参数：`level` 为日志级别；`message` 为日志文本。
- 返回值：无。
- 异常：无；所有日志实现异常均被吞掉。
- 备注：`Debug` 级别在未设置 `PLUGINKIT_DEBUG=1` 时直接丢弃。

## JSON API

### `pluginkit::json::Type`

- 定义：`enum class Type { Null, Bool, Int, UInt, Double, String, Array, Object };`
- 成员：`Null`、`Bool`、`Int`、`UInt`、`Double`、`String`、`Array`、`Object`。
- 备注：无。

### `pluginkit::json::typeName`

```cpp
const char * typeName(Type type) noexcept;
```

- 参数：`type` 为 JSON 类型。
- 返回值：`"null"`、`"bool"`、`"int64"`、`"uint64"`、`"double"`、`"string"`、`"array"`、`"object"`；未知值返回 `"unknown"`。
- 异常：无。
- 备注：用于错误消息与调试。

### `pluginkit::json::Value`

- 定义：`class Value`
- 类型别名：
  - `using Array = std::vector<Value>;`
  - `using Object = std::map<std::string, Value, std::less<>>;`
- 构造：
  - `Value()`
  - `Value(std::nullptr_t)`
  - `Value(bool)`
  - 模板 `Value(T)`：`std::integral<T>` 且非 `bool`，有符号装入 `int64`，超出 `int64` 的非负值装入 `uint64`
  - 模板 `Value(T)`：`std::floating_point<T>`，装入 `double`
  - `Value(std::string)`
  - `Value(const char *)`
  - `Value(Array)`
  - `Value(Object)`
- 拷贝/移动：支持拷贝构造、移动构造、拷贝赋值、移动赋值。
- 备注：解析完成后只读；容器通过 `shared_ptr` 共享，拷贝为浅拷贝。

### `Value::type`

```cpp
Type type() const noexcept;
```

- 参数：无。
- 返回值：当前 JSON 类型。
- 异常：无。
- 备注：无。

### `Value` 类型判定

```cpp
bool is_null() const noexcept;
bool is_bool() const noexcept;
bool is_int() const noexcept;
bool is_uint() const noexcept;
bool is_double() const noexcept;
bool is_number() const noexcept;
bool is_string() const noexcept;
bool is_array() const noexcept;
bool is_object() const noexcept;
```

- 参数：无。
- 返回值：`true` 表示类型匹配。
- 异常：无。
- 备注：`is_number()` 等价于 `is_int() || is_double()`。

### `Value::as_bool`

```cpp
bool as_bool() const;
```

- 参数：无。
- 返回值：布尔值。
- 异常：类型不符抛 `JsonTypeException`。
- 备注：无。

### `Value::as_int64`

```cpp
std::int64_t as_int64() const;
```

- 参数：无。
- 返回值：有符号整数。
- 异常：非 `Int`、或超出 `int64` 范围的 `UInt` 抛 `JsonTypeException`。
- 备注：接受 `Int` 与范围内的 `UInt`。

### `Value::as_uint64`

```cpp
std::uint64_t as_uint64() const;
```

- 参数：无。
- 返回值：无符号整数。
- 异常：非 `UInt`、或负 `Int` 抛 `JsonTypeException`。
- 备注：接受 `UInt` 与非负 `Int`。

### `Value::as_double`

```cpp
double as_double() const;
```

- 参数：无。
- 返回值：双精度浮点数。
- 异常：非 `Int` / `UInt` / `Double` 抛 `JsonTypeException`。
- 备注：无。

### `Value::as_string`

```cpp
const std::string & as_string() const;
```

- 参数：无。
- 返回值：字符串引用。
- 异常：非 `String` 抛 `JsonTypeException`。
- 备注：无。

### `Value::as_array`

```cpp
const Array & as_array() const;
```

- 参数：无。
- 返回值：数组引用。
- 异常：非 `Array` 抛 `JsonTypeException`。
- 备注：无。

### `Value::as_object`

```cpp
const Object & as_object() const;
```

- 参数：无。
- 返回值：对象引用。
- 异常：非 `Object` 抛 `JsonTypeException`。
- 备注：无。

### `Value::at`

```cpp
const Value & at(std::string_view key) const;
const Value & at(std::size_t index) const;
```

- 参数：`key` 为对象键；`index` 为数组下标。
- 返回值：对应值的引用。
- 异常：非对象、缺键、非数组、越界抛 `JsonTypeException`。
- 备注：无。

### `Value::operator[]`

```cpp
const Value & operator[](std::string_view key) const noexcept;
const Value & operator[](std::size_t index) const noexcept;
```

- 参数：`key` 为对象键；`index` 为数组下标。
- 返回值：命中时返回值引用；未命中返回静态 null 值引用。
- 异常：无。
- 备注：类型不符也返回静态 null 值引用。

### `Value::contains`

```cpp
bool contains(std::string_view key) const noexcept;
```

- 参数：`key` 为对象键。
- 返回值：对象且存在该键时返回 `true`。
- 异常：无。
- 备注：非对象返回 `false`。

### `Value::size`

```cpp
std::size_t size() const noexcept;
```

- 参数：无。
- 返回值：数组元素数或对象键数；其他类型返回 `0`。
- 异常：无。
- 备注：无。

### `Value::dump`

```cpp
std::string dump() const;
```

- 参数：无。
- 返回值：调试用序列化文本，2 空格缩进。
- 异常：无库定义异常。
- 备注：无。

### `Value::nullValue`

```cpp
static const Value & nullValue() noexcept;
```

- 参数：无。
- 返回值：全局静态 null 值引用。
- 异常：无。
- 备注：无。

### `pluginkit::json::parse`

```cpp
Value parse(std::string_view text);
```

- 参数：`text` 为 JSON 文本。
- 返回值：只读 JSON DOM。
- 异常：语法错误抛 `JsonParseException`，携带 1 基行列号。
- 备注：严格 RFC 8259；容忍 UTF-8 BOM 与 CRLF；深度上限 256；重复键与孤立代理为错误。

## 动态库 API

### `pluginkit::SharedLibrary`

- 定义：`class PLUGINKIT_PUBLIC SharedLibrary`
- 构造：`explicit SharedLibrary(const std::filesystem::path & path)`
- 析构：`~SharedLibrary()`
- 移动：支持移动构造与移动赋值，`noexcept`。
- 拷贝：删除。
- 参数：`path` 为动态库路径。
- 异常：打开失败抛 `LibraryLoadException`。
- 备注：POSIX 使用 `dlopen(RTLD_LAZY | RTLD_LOCAL)`；Windows 使用 `LoadLibraryExW`。

### `SharedLibrary::loadSymbol`

```cpp
void * loadSymbol(std::string_view name) const;
```

- 参数：`name` 为符号名。
- 返回值：符号地址。
- 异常：符号不存在抛 `LibraryLoadException`。
- 备注：无。

### `SharedLibrary::path`

```cpp
const std::filesystem::path & path() const noexcept;
```

- 参数：无。
- 返回值：构造时传入的库路径。
- 异常：无。
- 备注：无。

### `pluginkit::loadGlobalSymbol`

```cpp
void * loadGlobalSymbol(std::string_view name);
```

- 参数：`name` 为符号名。
- 返回值：找到时返回符号地址；未找到返回 `nullptr`。
- 异常：无。
- 备注：POSIX 使用 `dlsym(RTLD_DEFAULT, ...)`；Windows 使用 `GetModuleHandle(nullptr)` 与 `GetProcAddress`。

## 元对象与注册表 API

### `pluginkit::impl::extractTypeName`

```cpp
std::string extractTypeName(std::string_view pretty_function);
```

- 参数：`pretty_function` 为编译器函数签名字符串。
- 返回值：提取出的类型全名。
- 异常：无库定义异常。
- 备注：解析 `__PRETTY_FUNCTION__` 或 `__FUNCSIG__`。

### `pluginkit::impl::fullTypeName`

```cpp
template<class T>
std::string fullTypeName();
```

- 参数：无。
- 返回值：`T` 的全限定类型名。
- 异常：无库定义异常。
- 备注：与清单 `type` / `base_class_type` 字段对应。

### `pluginkit::impl::makeCtorArgsSignature`

```cpp
inline std::string makeCtorArgsSignature();

template<class First, class ... Rest>
std::string makeCtorArgsSignature();
```

- 参数：模板参数为构造参数类型。
- 返回值：零参版本返回空串；非零参版本返回 `typeid` 名以 `|` 连接的签名。
- 异常：无库定义异常。
- 备注：`typeid` 忽略 cv 与引用限定符。

### `pluginkit::impl::AbstractMetaObjectBase`

```cpp
class PLUGINKIT_PUBLIC AbstractMetaObjectBase
{
public:
  AbstractMetaObjectBase(
    std::string derived_class,
    std::string base_class,
    std::string typeid_base_class,
    std::string ctor_args_signature);
  virtual ~AbstractMetaObjectBase();

  const std::string & derivedClassName() const noexcept;
  const std::string & baseClassName() const noexcept;
  const std::string & typeidBaseClassName() const noexcept;
  const std::string & ctorArgsSignature() const noexcept;
  const std::string & associatedLibraryPath() const noexcept;
  void setAssociatedLibraryPath(std::string library_path);

  virtual void * createRaw(void * args_tuple) = 0;
};
```

- 构造参数：
  - `derived_class`：派生类全限定名。
  - `base_class`：基类全限定名。
  - `typeid_base_class`：`typeid(B).name()`。
  - `ctor_args_signature`：构造参数签名。
- 返回值：
  - `derivedClassName()`：派生类全限定名。
  - `baseClassName()`：基类全限定名。
  - `typeidBaseClassName()`：基类 `typeid` 名。
  - `ctorArgsSignature()`：构造参数签名。
  - `associatedLibraryPath()`：工厂所属库路径；宿主内建为空串。
  - `setAssociatedLibraryPath()`：无返回值。
  - `createRaw()`：指向新实例的 `void *`。
- 异常：`createRaw()` 的实现可抛 `CreateClassException`。
- 备注：`args_tuple` 指向 `std::tuple<Args...>`。

### `pluginkit::impl::MetaObject`

```cpp
template<class C, class B, class ... Args>
class MetaObject final : public AbstractMetaObjectBase
{
public:
  MetaObject();
  void * createRaw(void * args_tuple) override;
};
```

- 模板参数：`C` 为派生类；`B` 为基类；`Args...` 为构造参数类型。
- 参数：构造函数无参数；`createRaw` 的 `args_tuple` 指向 `std::tuple<Args...>`。
- 返回值：`createRaw` 返回 `new C(...)` 转换后的 `void *`。
- 异常：构造时 `static_assert` 要求 `std::is_constructible_v<C, Args...>`。
- 备注：构造时自注册进 `getLocalRegistry()`。

### `pluginkit::impl::kRegistryAccessorSymbol`

```cpp
inline constexpr char kRegistryAccessorSymbol[] = "pluginkit_get_meta_object_registry";
```

- 参数：无。
- 返回值：固定 C 符号名字符串。
- 异常：无。
- 备注：插件库与宿主内建注册方必须导出该符号。

### `pluginkit::impl::MetaObjectRegistry`

```cpp
class MetaObjectRegistry
{
public:
  void add(
    const std::string & base_class,
    const std::string & derived_class,
    AbstractMetaObjectBase * factory);

  AbstractMetaObjectBase * find(
    const std::string & base_class,
    const std::string & derived_class) const;

  std::vector<AbstractMetaObjectBase *> all() const;
  std::size_t size() const;
};
```

- 参数：
  - `add`：`base_class` 为基类全限定名；`derived_class` 为派生类全限定名；`factory` 为工厂裸指针。
  - `find`：`base_class` 与 `derived_class` 组成查找键。
- 返回值：
  - `add`：无。
  - `find`：命中返回工厂指针，未命中返回 `nullptr`。
  - `all`：全部工厂裸指针快照。
  - `size`：工厂数量。
- 异常：无库定义异常。
- 备注：`add` 对相同键执行覆盖；内部使用 `std::shared_mutex`。

### `pluginkit::impl::getLocalRegistry`

```cpp
inline PLUGINKIT_LOCAL MetaObjectRegistry & getLocalRegistry();
```

- 参数：无。
- 返回值：当前 DSO 的静态注册表引用。
- 异常：无。
- 备注：函数内静态，惰性初始化。

## 注册宏

### `PLUGINKIT_EXPORT_CLASS`

```cpp
PLUGINKIT_EXPORT_CLASS(Derived, Base)
```

- 参数：`Derived` 为默认构造的派生类；`Base` 为基类。
- 效果：实例化 `MetaObject<Derived, Base>` 并自注册。
- 异常：编译期 `static_assert(Derived 可由零参构造)`。
- 备注：在全局作用域调用。

### `PLUGINKIT_EXPORT_CLASS_WITH_ARGS`

```cpp
PLUGINKIT_EXPORT_CLASS_WITH_ARGS(Derived, Base, ArgsTuple)
```

- 参数：`Derived` 为派生类；`Base` 为基类；`ArgsTuple` 形如 `(std::string, int)`。
- 效果：实例化 `MetaObject<Derived, Base, Args...>` 并自注册。
- 异常：编译期 `static_assert(Derived 可由 Args... 构造)`。
- 备注：在全局作用域调用。

### `PLUGINKIT_EXPORT_CLASS_MULTI_BASE`

```cpp
PLUGINKIT_EXPORT_CLASS_MULTI_BASE(Derived, Bases)
```

- 参数：`Derived` 为派生类；`Bases` 形如 `(Base1, Base2)`。
- 效果：为每个基类实例化一个 `MetaObject<Derived, BaseN>` 并自注册。
- 异常：编译期 `static_assert(Derived 可由零参构造)`。
- 备注：支持 1 至 8 个基类。

### 固定注册表访问函数

```cpp
extern "C" inline PLUGINKIT_PLUGIN_EXPORT
const pluginkit::impl::MetaObjectRegistry &
pluginkit_get_meta_object_registry() noexcept;
```

- 参数：无。
- 返回值：当前 DSO 的注册表引用。
- 异常：无。
- 备注：包含 `pluginkit/register_macro.hpp` 时自动生成。

## 插件描述与清单 API

### `pluginkit::PluginDesc`

```cpp
struct PLUGINKIT_PUBLIC PluginDesc
{
  std::string lookup_name;
  std::string derived_class;
  std::string base_class;
  std::string description;
  std::string library_name;
  std::string library_path;
  std::string library_version;
  std::vector<std::string> dependencies;
  std::string manifest_path;
};
```

- 字段：
  - `lookup_name`：清单 `plugins[].name`。
  - `derived_class`：清单 `plugins[].type`。
  - `base_class`：清单 `plugins[].base_class_type`。
  - `description`：清单 `plugins[].description`，可空。
  - `library_name`：清单 `library.name`，缺省取 `library.path` 文件名主干。
  - `library_path`：清单 `library.path`；空串表示宿主内建。
  - `library_version`：清单 `library.version`，可空。
  - `dependencies`：清单 `plugins[].dependencies`，仅元数据。
  - `manifest_path`：清单文件路径；内存解析时为空。
- 备注：无。

### `pluginkit::PluginManifest::fromJson`

```cpp
static PluginManifest fromJson(
  std::string_view text, const std::string & manifest_path = "");
```

- 参数：`text` 为清单文本；`manifest_path` 用于错误消息与 `PluginDesc::manifest_path`。
- 返回值：解析后的清单。
- 异常：JSON 语法错误抛 `JsonParseException`；格式错误抛 `ManifestFormatException`。
- 备注：`schema_version` 必须为 `1`；未知字段忽略。

### `PluginManifest::fromJson` 格式校验

- 根节点：必须是对象。
- `schema_version`：必填，整数，值为 `1`。
- `library`：必填，对象。
- `library.path`：必填，字符串，无控制字符；相对名按平台变体解析，绝对路径直接使用，空串表示宿主内建。
- `library.name`：可选字符串；存在但类型不符抛 `ManifestFormatException`；缺省时取 `library.path` 文件名主干。
- `library.version`：可选字符串；存在但类型不符抛 `ManifestFormatException`。
- `plugins`：必填，数组。
- `plugins[]`：每项必须是对象。
- `plugins[].name`：必填，非空查找名；允许字母、数字、`_`、`.`、`/`、`-`、`:`。
- `plugins[].type`：必填，类型名；非空、无控制字符、首尾无空白。
- `plugins[].base_class_type`：必填，类型名；校验同 `type`。
- `plugins[].description`：可选字符串；存在但类型不符抛 `ManifestFormatException`。
- `plugins[].dependencies`：可选字符串数组；元素必须为合法查找名；类型不符抛 `ManifestFormatException`。
- 同一清单内重复查找名：抛 `ManifestFormatException`。

### `pluginkit::PluginManifest::fromFile`

```cpp
static PluginManifest fromFile(const std::filesystem::path & path);
```

- 参数：`path` 为清单文件路径。
- 返回值：解析后的清单。
- 异常：文件无法读取抛 `ManifestFormatException`；格式错误同 `fromJson`。
- 备注：`PluginDesc::manifest_path` 为 `path.lexically_normal().string()`。

### `PluginManifest::schemaVersion`

```cpp
int schemaVersion() const noexcept;
```

- 参数：无。
- 返回值：清单 schema 版本。
- 异常：无。
- 备注：当前固定为 `1`。

### `PluginManifest::libraryPath`

```cpp
const std::string & libraryPath() const noexcept;
```

- 参数：无。
- 返回值：清单 `library.path`。
- 异常：无。
- 备注：空串表示宿主内建。

### `PluginManifest::libraryName`

```cpp
const std::string & libraryName() const noexcept;
```

- 参数：无。
- 返回值：库逻辑名。
- 异常：无。
- 备注：无。

### `PluginManifest::libraryVersion`

```cpp
const std::string & libraryVersion() const noexcept;
```

- 参数：无。
- 返回值：库版本字符串，可空。
- 异常：无。
- 备注：无。

### `PluginManifest::plugins`

```cpp
const std::vector<PluginDesc> & plugins() const noexcept;
```

- 参数：无。
- 返回值：插件描述列表。
- 异常：无。
- 备注：无。

### `PluginManifest::manifestPath`

```cpp
const std::string & manifestPath() const noexcept;
```

- 参数：无。
- 返回值：清单路径；内存解析时可为空。
- 异常：无。
- 备注：无。

### `pluginkit::ManifestLocator::findManifests`

```cpp
static std::vector<std::filesystem::path> findManifests(
  const std::vector<std::filesystem::path> & explicit_paths,
  const std::vector<std::filesystem::path> & extra_search_dirs = {});
```

- 参数：`explicit_paths` 为显式文件或目录；`extra_search_dirs` 为额外搜索目录。
- 返回值：去重后的清单绝对路径，按发现顺序排列。
- 异常：无库定义异常；不存在的路径输出 `Warn` 日志后跳过。
- 备注：发现顺序为显式路径、`extra_search_dirs`、`PLUGINKIT_PLUGIN_PATH`、可执行文件目录、`<exe_dir>/../share/pluginkit`、当前目录；目录非递归扫描，文件名按字典序排列。

### `ManifestLocator::executablePath`

```cpp
static std::filesystem::path executablePath();
```

- 参数：无。
- 返回值：当前进程可执行文件路径；失败返回空路径。
- 异常：无。
- 备注：Windows 使用 `GetModuleFileNameW`；macOS 使用 `_NSGetExecutablePath`；Linux 使用 `/proc/self/exe`。

### `ManifestLocator::environmentSearchDirs`

```cpp
static std::vector<std::filesystem::path> environmentSearchDirs();
```

- 参数：无。
- 返回值：`PLUGINKIT_PLUGIN_PATH` 中的目录列表；变量未设置返回空。
- 异常：无。
- 备注：Windows 分隔符为 `;`；POSIX 分隔符为 `:`。

## 多库加载器 API

### `pluginkit::MultiLibraryClassLoader`

- 定义：`class PLUGINKIT_PUBLIC MultiLibraryClassLoader`
- 构造：`MultiLibraryClassLoader()`
- 析构：`~MultiLibraryClassLoader()`
- 拷贝：删除。
- 参数：无。
- 异常：无库定义异常。
- 备注：析构时先清空工厂快照再卸载库。

### `MultiLibraryClassLoader::loadLibrary`

```cpp
void loadLibrary(const std::string & absolute_path);
```

- 参数：`absolute_path` 为库绝对路径；空串表示宿主内建注册表。
- 返回值：无。
- 异常：打开库失败、缺少注册表访问函数抛 `LibraryLoadException`。
- 备注：已加载时引用计数 `+1`。

### `MultiLibraryClassLoader::unloadLibrary`

```cpp
int unloadLibrary(const std::string & absolute_path);
```

- 参数：`absolute_path` 为库绝对路径；空串表示宿主内建注册表。
- 返回值：剩余引用计数；归零卸载时返回 `0`。
- 异常：库未加载抛 `LibraryUnloadException`。
- 备注：引用计数 `-1`；归零时清空快照并卸载。

### `MultiLibraryClassLoader::isLibraryLoaded`

```cpp
bool isLibraryLoaded(const std::string & absolute_path) const;
```

- 参数：`absolute_path` 为库绝对路径；空串表示宿主内建注册表。
- 返回值：已加载返回 `true`。
- 异常：无库定义异常。
- 备注：无。

### `MultiLibraryClassLoader::getRegisteredLibraries`

```cpp
std::vector<std::string> getRegisteredLibraries() const;
```

- 参数：无。
- 返回值：已加载库路径，按字典序；宿主内建以空串表示。
- 异常：无库定义异常。
- 备注：无。

### `MultiLibraryClassLoader::getMetaObject`

```cpp
impl::AbstractMetaObjectBase * getMetaObject(
  const std::string & base_class,
  const std::string & derived_class) const;
```

- 参数：`base_class` 为基类全限定名；`derived_class` 为派生类全限定名。
- 返回值：命中返回工厂指针；未找到返回 `nullptr`。
- 异常：无库定义异常。
- 备注：仅查询已加载库的工厂快照；命中第一个返回。

### `MultiLibraryClassLoader::getMetaObjectsForLibrary`

```cpp
std::vector<impl::AbstractMetaObjectBase *> getMetaObjectsForLibrary(
  const std::string & absolute_path) const;
```

- 参数：`absolute_path` 为库绝对路径；空串表示宿主内建注册表。
- 返回值：工厂裸指针快照；库未加载返回空。
- 异常：无库定义异常。
- 备注：无。

## 类加载器 API

### `pluginkit::ClassLoader<T>`

- 定义：`template<class T> class ClassLoader`
- 类型别名：
  - `using SharedPtr = std::shared_ptr<T>;`
  - `using UniquePtr = std::unique_ptr<T, detail::PluginDeleter>;`
- 构造：
  ```cpp
  explicit ClassLoader(
    std::string base_class,
    std::vector<std::filesystem::path> manifest_paths = {},
    Options options = {});
  ```
- 构造参数：
  - `base_class`：基类全限定名。
  - `manifest_paths`：显式清单文件或目录。
  - `options`：额外搜索配置。
- 构造异常：`ManifestFormatException`、`JsonParseException`。
- 拷贝/移动：全部删除。
- 备注：构造时扫描清单；查询持共享锁，创建/加载/刷新持独占锁。

### `ClassLoader<T>::Options`

```cpp
struct Options
{
  std::vector<std::filesystem::path> search_paths{};
};
```

- 字段：`search_paths` 为额外搜索目录。
- 返回值：无。
- 异常：无。
- 备注：优先级低于显式清单路径。

### `ClassLoader<T>::createSharedInstance`

```cpp
template<typename... Args>
SharedPtr createSharedInstance(const std::string & lookup_name, Args && ... args);
```

- 参数：`lookup_name` 为查找名；`args` 为构造参数。
- 返回值：`std::shared_ptr<T>`；销毁时自动释放库引用计数。
- 异常：`PluginNotFoundException`、`LibraryLoadException`、`CreateClassException`。
- 备注：隐式加载类所属库。

### `ClassLoader<T>::createUniqueInstance`

```cpp
template<typename... Args>
UniquePtr createUniqueInstance(const std::string & lookup_name, Args && ... args);
```

- 参数：`lookup_name` 为查找名；`args` 为构造参数。
- 返回值：`std::unique_ptr<T, detail::PluginDeleter>`；销毁时自动释放库引用计数。
- 异常：`PluginNotFoundException`、`LibraryLoadException`、`CreateClassException`。
- 备注：隐式加载类所属库。

### `ClassLoader<T>::createUnmanagedInstance`

```cpp
template<typename... Args>
T * createUnmanagedInstance(const std::string & lookup_name, Args && ... args);
```

- 参数：`lookup_name` 为查找名；`args` 为构造参数。
- 返回值：裸指针。
- 异常：`PluginNotFoundException`、`LibraryLoadException`、`CreateClassException`。
- 备注：调用方必须在库卸载前销毁对象。

### `ClassLoader<T>::getDeclaredClasses`

```cpp
std::vector<std::string> getDeclaredClasses() const;
```

- 参数：无。
- 返回值：已声明查找名，按字典序。
- 异常：无库定义异常。
- 备注：不触发库加载。

### `ClassLoader<T>::getClassDescription`

```cpp
std::string getClassDescription(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：插件描述，可为空串。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：无。

### `ClassLoader<T>::getClassType`

```cpp
std::string getClassType(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：派生类全限定名。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：无。

### `ClassLoader<T>::getBaseClassType`

```cpp
std::string getBaseClassType() const;
```

- 参数：无。
- 返回值：加载器管理的基类全限定名。
- 异常：无。
- 备注：无。

### `ClassLoader<T>::getClassLibraryPath`

```cpp
std::string getClassLibraryPath(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：解析后的库路径；解析失败返回清单原始声明值；宿主内建返回空串。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：解析失败不抛 `LibraryLoadException`。

### `ClassLoader<T>::getPluginManifestPath`

```cpp
std::string getPluginManifestPath(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：清单文件路径。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：无。

### `ClassLoader<T>::getClassDependencies`

```cpp
std::vector<std::string> getClassDependencies(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：依赖插件查找名列表。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：仅元数据，不自动加载。

### `ClassLoader<T>::isClassAvailable`

```cpp
bool isClassAvailable(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：已声明返回 `true`。
- 异常：无。
- 备注：不尝试加载。

### `ClassLoader<T>::isClassLoaded`

```cpp
bool isClassLoaded(const std::string & lookup_name) const;
```

- 参数：`lookup_name` 为查找名。
- 返回值：所属库已加载返回 `true`；路径解析失败返回 `false`。
- 异常：未声明抛 `PluginNotFoundException`。
- 备注：无。

### `ClassLoader<T>::getRegisteredLibraries`

```cpp
std::vector<std::string> getRegisteredLibraries() const;
```

- 参数：无。
- 返回值：已加载库路径；宿主内建以空串表示。
- 异常：无库定义异常。
- 备注：无。

### `ClassLoader<T>::loadLibraryForClass`

```cpp
void loadLibraryForClass(const std::string & lookup_name);
```

- 参数：`lookup_name` 为查找名。
- 返回值：无。
- 异常：`PluginNotFoundException`、`LibraryLoadException`。
- 备注：引用计数 `+1`，幂等。

### `ClassLoader<T>::unloadLibraryForClass`

```cpp
int unloadLibraryForClass(const std::string & lookup_name);
```

- 参数：`lookup_name` 为查找名。
- 返回值：剩余引用计数。
- 异常：`PluginNotFoundException`、`LibraryLoadException`、`LibraryUnloadException`。
- 备注：引用计数 `-1`，归零时卸载。

### `ClassLoader<T>::refreshDeclaredClasses`

```cpp
void refreshDeclaredClasses();
```

- 参数：无。
- 返回值：无。
- 异常：`ManifestFormatException`、`JsonParseException`。
- 备注：重新扫描清单并重建声明列表；不影响已加载库。

### `pluginkit::detail::PluginDeleter`

```cpp
class PluginDeleter
{
public:
  PluginDeleter() = default;
  PluginDeleter(std::shared_ptr<MultiLibraryClassLoader> loader, std::string library_path);

  template<class U>
  void operator()(U * instance) const noexcept;
};
```

- 参数：`loader` 为多库管理器；`library_path` 为库路径。
- 返回值：`operator()` 无返回值。
- 异常：`operator()` 内吞掉卸载异常。
- 备注：先 `delete instance`，再减少库引用计数。

### `pluginkit::detail::resolveLibraryPath`

```cpp
std::string resolveLibraryPath(
  const std::string & declared_path, const std::string & manifest_path);
```

- 参数：`declared_path` 为清单声明的库路径；`manifest_path` 为清单路径。
- 返回值：解析后的绝对路径；`declared_path` 为空时返回空串。
- 异常：解析失败抛 `LibraryLoadException`，异常文本包含所有已尝试路径。
- 备注：候选目录顺序为清单目录、当前目录、可执行文件目录、`<exe_dir>/../lib`、`<exe_dir>/../bin`；平台变体见下。

### 平台库名变体

| 平台 | 变体 |
|---|---|
| Windows | 原名、`原名.dll`、`lib原名.dll` |
| macOS | 原名、`lib原名.dylib`、`原名.dylib` |
| Linux | 原名、`lib原名.so`、`原名.so` |

## CMake 集成宏

### `pluginkit_export_plugin_description_file`

```cmake
pluginkit_export_plugin_description_file(<target> <manifest_path>)
```

- 参数：`<target>` 为已存在的 CMake 目标；`<manifest_path>` 为清单路径，相对路径基于调用方源码目录。
- 返回值：无。
- 异常：目标不存在或清单不存在时 `FATAL_ERROR`。
- 效果：链接 `pluginkit::pluginkit`；调用 `pluginkit_hide_library_symbols`；安装清单到 `share/pluginkit`。
- 备注：`find_package(pluginkit)` 后可用。

### `pluginkit_export_in_process_plugin_manifest`

```cmake
pluginkit_export_in_process_plugin_manifest(<manifest_path>)
```

- 参数：`<manifest_path>` 为清单路径，相对路径基于调用方源码目录。
- 返回值：无。
- 异常：清单不存在时 `FATAL_ERROR`。
- 效果：安装清单到 `share/pluginkit`。
- 备注：宿主内建插件场景使用。

### `pluginkit_hide_library_symbols`

```cmake
pluginkit_hide_library_symbols(<target>)
```

- 参数：`<target>` 为 CMake 目标。
- 返回值：无。
- 异常：无。
- 效果：设置 `CXX_VISIBILITY_PRESET hidden` 与 `VISIBILITY_INLINES_HIDDEN ON`。
- 备注：保证各 DSO 持有独立注册表。

## 命令行工具

### `pluginkit_list_plugins`

```text
pluginkit_list_plugins [--verbose|-v] [--help|-h] [search_dir...]
```

- 参数：
  - `--verbose`、`-v`：输出搜索路径、清单绝对路径和解析后的库路径。
  - `--help`、`-h`：输出帮助并退出。
  - `search_dir`：追加清单搜索目录。
- 返回值：退出码 `0` 或 `1`。
- 异常：清单解析失败输出 `[error]` 并计入失败数；不抛出到进程外。
- 备注：搜索顺序为显式目录、`PLUGINKIT_PLUGIN_PATH`、默认目录。

## 环境变量

| 变量 | 取值 | 读取方 | 行为 |
|---|---|---|---|
| `PLUGINKIT_PLUGIN_PATH` | 目录列表 | `ManifestLocator::environmentSearchDirs` | Windows 用 `;` 分隔；POSIX 用 `:` 分隔 |
| `PLUGINKIT_DEBUG` | `1` | `pluginkit::detail::log` | 开启 `Debug` 级日志；其他值不开启 |

## CMake 构建选项

| 选项 | 默认值 | 行为 |
|---|---|---|
| `PLUGINKIT_BUILD_TESTS` | 顶层构建 `ON`；作为子工程 `OFF` | 构建测试并注册 CTest |
| `PLUGINKIT_BUILD_TOOLS` | `ON` | 构建 `pluginkit_list_plugins` |

## find_package 信息

| 项 | 内容 |
|---|---|
| 包名 | `pluginkit` |
| 版本 | `0.1.0` |
| 版本兼容 | `SameMajorVersion` |
| 导出目标 | `pluginkit::pluginkit` |
| 配置文件 | `<libdir>/cmake/pluginkit/pluginkit-config.cmake` |
| 版本文件 | `<libdir>/cmake/pluginkit/pluginkit-config-version.cmake` |
| 附加宏 | `pluginkit-extras.cmake`、`pluginkit_hide_library_symbols.cmake` |
