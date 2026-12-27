# C++ namespace 速记｜用 MultiTPS 的瞄准标签理解作用域

**一句话记忆**　`namespace` 给名字划分作用域，`::` 表示去哪个作用域找名字。`TpsGameplayTags::State_Aiming` 读作“在 TpsGameplayTags 中查找 State_Aiming”。

## 从普通 C++ 看懂 UE 宏

假设想在好几个源文件里使用同一个变量。下面的整数只用来演示声明与定义。

```cpp
// Example.h
#pragma once
namespace Example
{
    extern int Count;
}
```

```cpp
// Example.cpp
#include "Example.h"
namespace Example
{
    int Count = 0;
}
```

其他文件包含 `Example.h` 后可以写 `++Example::Count;`。两处 `namespace Example` 打开同一个命名空间。`extern` 在这里告诉编译器变量已声明，定义由另一个位置提供。这个非 inline 全局变量只定义一次。漏定义常导致链接错误，在头文件里直接定义则可能重复定义。

## 对照项目

| 示例 | MultiTPS | 用途 |
|---|---|---|
| `namespace Example` | `namespace TpsGameplayTags` | 组织名称，避免同名冲突 |
| `extern int Count` | `UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming)` | 公开声明标签变量 |
| `int Count = 0` | `UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming, "State.Aiming", "角色正在瞄准")` | 在一个 CPP 中定义并注册 |
| `Example::Count` | `TpsGameplayTags::State_Aiming` | 访问已有定义 |

`MULTITPS_API` 管理模块间符号导入导出。`namespace` 不负责注册或网络复制。蓝图选择的路径仍是 `State.Aiming`。

## 三个常见问题

- **为什么不用类？** 这里只需要一组共享名字，不需要创建对象。需要实例数据、私有成员或构造规则时再考虑 class 或 struct。命名空间可以在多个文件中重新打开。
- **同一个标签是否让所有玩家一起瞄准？** 每个进程共享标签标识，每个角色的能力系统组件单独维护自己的标签计数。就像共用同一个字段名，各自填写自己的值。
- **为什么不能继续用 STATIC 宏？** 文件内的 static 变量只能在该编译单元直接引用。需要共享时用公开声明和唯一的外部定义。只在一个 CPP 使用的辅助函数也可以放进匿名命名空间。

复习题：将 C++ 变量改名但保留 `"State.Aiming"`，哪里要改？答：同步修改 C++ 声明、定义和引用。蓝图标签路径保持不变。
