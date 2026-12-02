# 文档索引

本目录收录 pluginkit 的使用、操作、API 与设计文档。

| 文档 | 作用 | 适合读者 | 什么时候读 |
|---|---|---|---|
| [`index.md`](index.md) | 文档索引与阅读路径 | 所有人 | 开始浏览文档前 |
| [`tutorial.md`](tutorial.md) | 从零跟做的入门教程：安装工具、构建库、创建插件工程、运行宿主 | 新手 | 第一次使用 pluginkit |
| [`how-to.md`](how-to.md) | 面向具体问题的操作步骤：注册插件、传参、多基类、内建插件、搜索路径、日志、库管理等 | 已有基础的插件作者或宿主开发者 | 需要完成某个具体任务时 |
| [`reference.md`](reference.md) | API、参数、返回值、异常、错误码、CMake 宏、CLI 参数与环境变量 | 需要准确接口信息的开发者 | 写代码、排查编译或运行错误时 |
| [`explanation.md`](explanation.md) | 设计哲学、架构图、为什么采用当前方案以及不承担的设计边界 | SDK 使用者、架构评审者、维护者 | 想理解系统行为与取舍时 |
| [`design.md`](design.md) | 原始设计说明书：需求、架构、清单规范、各层设计、异常体系、CMake 集成、对比与里程碑 | 维护者、贡献者、设计评审者 | 需要追溯设计意图或规范背景时 |

## 阅读路径

### 第一次使用

1. [`tutorial.md`](tutorial.md)
2. [`how-to.md`](how-to.md)
3. [`reference.md`](reference.md)

### 开发插件

1. [`tutorial.md`](tutorial.md)
2. [`how-to.md`](how-to.md) 中的“如何新增一个插件”“如何给插件传入构造参数”“如何把一个类注册到多个基类”
3. [`reference.md`](reference.md) 中的注册宏、`ClassLoader<T>`、CMake 集成宏

### 集成宿主

1. [`tutorial.md`](tutorial.md)
2. [`how-to.md`](how-to.md) 中的“如何配置清单搜索路径”“如何替换日志实现并开启 Debug”“如何显式加载和卸载插件库”
3. [`reference.md`](reference.md) 中的异常、`ClassLoader<T>`、`MultiLibraryClassLoader`

### 理解设计

1. [`explanation.md`](explanation.md)
2. [`design.md`](design.md)
3. [`reference.md`](reference.md)

## 文档优先级

- 接口签名、参数、返回值、异常：以 [`reference.md`](reference.md) 和公共头文件为准。
- 具体操作步骤：以 [`how-to.md`](how-to.md) 和 [`tutorial.md`](tutorial.md) 为准。
- 设计背景与方案取舍：以 [`explanation.md`](explanation.md) 为准。
- 原始规范与里程碑：以 [`design.md`](design.md) 为准；若与当前实现存在差异，以代码和 [`reference.md`](reference.md) 为准。
