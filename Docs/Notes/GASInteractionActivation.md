# GAS 交互能力联网激活实现笔记

记录场景：为按 E 拾取武器接入 GAS，先验证本地输入能让服务器执行一次交互能力。

## 1. 学习目标

- 跑通能力系统组件（ASC）的生命周期、服务器授予和拥有客户端的激活请求。
- 将输入和网络接入复用于后续的武器拾取能力。

## 2. 需求与验收标准

单机、监听主机和远端玩家各按一次 E，应各在权威端触发一次测试能力。按住时只执行一次，松开再按可以再次激活。其他客户端无需执行该能力。

## 3. 核心概念预习

`OwnerActor` 是能力数据的拥有者，`AvatarActor` 是实际使用能力的场景角色。本版 ASC 跟随角色实例，所以两者都是 `ATpsCharacter`。角色销毁后，新角色用自己的 ASC 重新授予能力。

## 4. 类型与职责设计

- `ATpsCharacter` 创建已有的 `UTpsAbilitySystemComponent`，实现 `IAbilitySystemInterface`，并在开局、被控制和客户端收到控制器后初始化 Actor Info。解除控制时刷新控制关系。
- `UTpsGameplayAbilityBase` 继承运行时类型 `UGameplayAbility`。测试流程由它的蓝图子类编排。

## 5. 分步实现流程

1. 保留现有 GAS 模块依赖和 Enhanced Input 映射。
2. 在角色蓝图默认值配置 `InteractAction` 与 `InteractAbility`，在 `Started` 事件请求激活。
3. 服务器初始化角色的 ASC 后授予交互能力。重复初始化时用能力类查找已有条目，避免重复授予。

## 6. GAS 运行时流程

`IA_E-Pickup` → `ATpsCharacter::ActivateInteractAbility` → `TryActivateAbilityByClass` → 服务器执行测试能力 → `EndAbility`。测试能力仅验证激活和结束，本阶段的配置只需要输入和 Ability 类。

## 7. 网络执行流程

服务器持有权威的能力授予状态。拥有客户端收到授予信息后，由 GAS 的内置网络请求申请激活。服务器 ASC 验证远端的请求并执行能力，监听主机可直接在权威端激活。测试蓝图使用 `Server Only` 执行策略。角色的 `Mixed` 模式控制 Gameplay Effect 复制，本阶段只验证授予和激活。

## 8. 蓝图连线概要

以 `TpsGameplayAbilityBase` 为父类创建 `GA_TestActivation`。类默认值中设置 `Net Execution Policy = Server Only`，`Net Security Policy = Client Or Server`。事件图连接 `Event ActivateAbility` → `Print String` → `End Ability`。用 `Get Avatar Actor from Actor Info` 的显示名称区分触发测试的角色，勾选 `Print to Log`。

## 9. 配置清单

- `IMC_Default` 将 `IA_E-Pickup` 映射到 E，动作值类型使用 Digital (Bool)。
- `BP_TpsCharacter` 的 `Interact Action` 选择 `IA_E-Pickup`，`Interact Ability` 选择 `GA_TestActivation`。
- 在 `BlasterMap` 使用 `BP_TpsGameMode`，确认默认 Pawn 和控制器分别为 `BP_TpsCharacter` 和 `BP_TpsPlayerController`。

## 10. 验证与调试

UE 5.7 的 `MultiTPSEditor Win64 Development` 编译和链接通过。

待作者运行验收：先在单机 PIE 按住、松开并再次按 E，然后在双玩家监听服务器 PIE 分别操作主机与远端窗口。在 Output Log 核对同一个物理按键只产生一条对应角色的服务器记录。必要时在 `InitializeAbilitySystem` 和 `ActivateInteractAbility` 设断点，检查是否成功授予及本地 ASC 是否收到相应的能力条目。

## 11. 复盘与迁移

先验证授予及激活，再将角色蓝图的能力类切换成实际拾取能力。配置引用放在蓝图默认值，便于用同一输入更换测试和正式能力。装备后的持久状态由角色或武器保存。

## 12. 可复用提示词

- 为现有角色接入一条由 Enhanced Input 触发、服务器执行的 GAS 能力，列出蓝图配置和双玩家验收步骤。
- 排查远端按键没有激活能力，按输入映射、能力授予、Actor Info、执行策略和权限的顺序检查。
