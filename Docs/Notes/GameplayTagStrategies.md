# GameplayTag 的三种管理方案与 MULTITPS_API

记录场景：MultiTPS 为 GA_Aim 注册 `State.Aiming`，随后把角色文件内的标签迁移到共享命名空间。本文比较三种 C++ 写法，只有方案三是当前工程实现。

## 1. 如何选

| 方案 | 其他 CPP 如何访问 | 初始化方式 | 适用场景 |
|---|---|---|---|
| 文件内原生标签 | 不能直接引用该文件私有变量 | 原生宏自动注册 | 只有一个 CPP 使用的实现细节 |
| Aura 风格共享结构体 | `FTpsGameplayTags::Get().State_Aiming` | 项目显式调用初始化函数 | 要在启动时一起构建标签与关联表 |
| 命名空间 + 原生宏 | `TpsGameplayTags::State_Aiming` | 原生宏自动注册 | 多处共享稳定的标签标识，MultiTPS 当前选择 |

先问哪些文件要直接引用它，再问有没有必须一起初始化的数据。数量多也可以用命名空间分组。三个示例互为替代，复习时不要把它们同时贴进工程。

## 2. 方案一：文件内定义

```cpp
// TpsCharacter.cpp
#include "NativeGameplayTags.h"

namespace TpsAim
{
    UE_DEFINE_GAMEPLAY_TAG_STATIC(StateAiming, "State.Aiming");
}
```

`STATIC` 限制 C++ 变量的链接范围。其他编译单元无法直接引用这个变量，但注册完成后蓝图仍能按路径选择 `State.Aiming`。只有角色使用时很简洁。若多个系统开始重复拼写路径，就值得提取公开声明。

## 3. 方案二：Aura 风格共享结构体

参考 Aura 笔记《如何将很多属性值传给UserWidget呢(自定义GameplayTags创建)》。用一个静态实例保存标签，通过只读访问器取出，在项目启动阶段调用初始化函数。以下是最小示意。

```cpp
// 头文件
struct FTpsGameplayTags
{
    static const FTpsGameplayTags& Get() { return Tags; }
    static void InitializeNativeGameplayTags();
    FGameplayTag State_Aiming;

private:
    FTpsGameplayTags() = default;
    static FTpsGameplayTags Tags;
};

// 源文件，包含 GameplayTagsManager.h 和上面的头文件
FTpsGameplayTags FTpsGameplayTags::Tags;

void FTpsGameplayTags::InitializeNativeGameplayTags()
{
    Tags.State_Aiming = UGameplayTagsManager::Get().AddNativeGameplayTag(
        FName(TEXT("State.Aiming")), TEXT("角色正在瞄准"));
}
```

这里静态的是共享实例和访问入口，标签字段可以是普通成员。Aura 通过自定义 AssetManager 的 StartInitialLoading 安排初始化，必须保证原生标签注册窗口尚未关闭、业务代码还未读取这些字段。适合顺便构建“伤害类型 → 对应抗性”等关联表。代价是要维护初始化时序，标签定义也容易和业务规则混在一起。

UE 5.7 的 GameplayAbilitiesModule.cpp 在首次创建 AbilitySystemGlobals 时已经调用 InitGlobalData。它与项目手动注册标签是两项独立工作。MultiTPS 当前无需为此替换 AssetManager。

## 4. 方案三：MultiTPS 的共享原生标签

```cpp
// Public/GameplayTags/TpsGameplayTags.h
#pragma once
#include "NativeGameplayTags.h"

namespace TpsGameplayTags
{
    MULTITPS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming);
}
```

```cpp
// Private/GameplayTags/TpsGameplayTags.cpp
#include "GameplayTags/TpsGameplayTags.h"

namespace TpsGameplayTags
{
    UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Aiming, "State.Aiming", "角色正在瞄准");
}
```

使用处包含该头文件，调用 `AbilitySystemComponent->HasMatchingGameplayTag(TpsGameplayTags::State_Aiming)`。同一个变量可以用于查询、注册监听和解除监听。以后增加标签时，公开声明一次，在一个 CPP 中定义一次，使用处引用变量。标签的业务映射可以另放数据资产。

## 5. 把 MULTITPS_API 和 extern 分开理解

假设角色和武器分别在两个 CPP 中，都编进 MultiTPS。它们只需要看见同一个外部声明，链接器就能在模块内找到唯一定义。假设又增加一个独立的调试模块，需要直接读取这个变量。在 Windows 模块化编辑器构建中，这次访问要跨 DLL 边界。

| 写法 | 解决的问题 |
|---|---|
| `namespace TpsGameplayTags` | 名字属于哪个作用域 |
| `UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Aiming)` | 展开成 `extern FNativeGameplayTag State_Aiming;`，让多个源文件知道它的名字和类型 |
| `MULTITPS_API` | 由 UnrealBuildTool 按模块名和构建上下文提供导出或导入修饰 |
| `UE_DEFINE_GAMEPLAY_TAG_COMMENT` | 提供该变量的定义，构造原生标签并注册 |

在本机 Win64 Editor 构建中，编译 MultiTPS 时，头文件声明等效于以下第一行。另一个依赖 MultiTPS 的 DLL 模块包含同一头文件时，通常等效于第二行。这里只是展示两次不同的编译。

```cpp
__declspec(dllexport) extern FNativeGameplayTag State_Aiming;
__declspec(dllimport) extern FNativeGameplayTag State_Aiming;
```

单体构建中模块 API 宏通常展开为空。跨模块使用时，消费方还要在 Build.cs 声明相应依赖，并包含可访问的公开头文件。Public 目录解决头文件可见性，导出宏解决二进制符号可见性。缺少导出可能导致链接失败，即便编辑器可以跳转到声明。

## 6. 回到瞄准功能

三种方案都只决定如何取得标签标识。每个角色的能力系统组件分别维护自己的标签计数。GA_Aim 的 Activation Owned Tags 决定角色何时拥有标签，GAS 的复制策略决定其他玩家何时收到状态。MULTITPS_API 不负责蓝图暴露、输入绑定或网络同步。

迁移时保持字符串 `State.Aiming` 不变，蓝图无需因 C++ 变量改名重新选标签。若字符串本身改名，应检查蓝图引用、配置和标签重定向。

## 7. 自查与复习

1. 查看 NativeGameplayTags.h 第 31 行，确认外部声明宏的展开。查看本机生成的 Definitions.MultiTPS.h，确认 MULTITPS_API 的构建定义。生成文件只用于排查，不要手改。
2. 本项目 MultiTPSEditor Win64 Development 已编译链接通过。在可使用 Visual Studio 工具的 PowerShell 中，从项目根目录运行下列命令。本次已在导出表中查到 `FNativeGameplayTag TpsGameplayTags::State_Aiming`。

```powershell
dumpbin.exe /exports Binaries/Win64/UnrealEditor-MultiTPS.dll | Select-String 'State_Aiming'
```

3. 若报未解析的外部符号，检查定义是否存在、命名空间是否一致、是否误用了 STATIC，以及模块依赖和导出宏。若符号正常但玩家姿势不同步，检查能力是否激活、标签计数和复制设置。多人表现仍待作者在编辑器验证。

复习题：给同模块的武器类增加标签查询，需要再注册一次吗？不需要。包含公开头文件并使用已有变量即可。若改成另一个 DLL 直接访问，再检查模块依赖和导出。
