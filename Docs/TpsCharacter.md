# TpsCharacter 摄像机与移动

> 公开版使用 UE 5.7.4，提供 C++、工程依赖与配置说明。项目和插件的 Content 目录未发布。运行前需自行准备地图、输入、角色蓝图与动画，并配置[装备能力](Notes/GASWeaponPickup.md)、[瞄准](Notes/GASAim.md)和[开火](Notes/GASFire.md)。

## 功能目标与范围

`ATpsCharacter` 提供第三人称摄像机和基于 Enhanced Input 的相机相对移动。机械臂负责摄像机距离和控制器旋转；角色读取 `IA_Move` 的二维输入并调用 `AddMovementInput`，并分别使用 `IA_Turn` 和 `IA_Look` 处理左右与上下视角。

## 组件与职责

- `USpringArmComponent`：挂接到角色根组件，默认长度为 `300.0f`，使用 Pawn 控制器旋转。
- `UCameraComponent`：挂接到机械臂末端，不重复应用控制器旋转。
- `ATpsCharacter`：绑定 `IA_Move`、`IA_Turn`、`IA_Look` 和 `IA_Jump`，仅使用控制器 Yaw 计算水平前后左右方向；空手时角色启用朝向移动方向，关闭控制器直接驱动角色 Yaw。
- `ATpsPlayerController`：在本地控制器的 `BeginPlay` 中向 Enhanced Input 子系统添加 `IMC_Default`。

## 配置清单

- `MoveAction` 设置为 `/Game/Input/Actions/IA_Move`。
- `TurnAction` 设置为 `/Game/Input/Actions/IA_Turn`。
- `LookAction` 设置为 `/Game/Input/Actions/IA_Look`。
- `JumpAction` 设置为 `/Game/Input/Actions/IA_Jump`。
- `DefaultMappingContext` 设置为 `/Game/Input/IMC_Default`。
- 空手时 `bOrientRotationToMovement` 设置为 `true`，`bUseControllerRotationYaw` 设置为 `false`，让角色转向移动方向以配合 Idle/Walk/Run 前进动画。
- GameMode 使用对应的角色和 PlayerController 蓝图。

## 网络行为

输入由拥有角色的本地客户端产生。`AddMovementInput` 交给 Character Movement Component 处理，使用 Unreal 内置网络移动流程同步；服务器仍是位置和移动结果的最终权威。本功能不新增自定义移动 RPC。

## 验证与限制

由项目作者在 Unreal Editor 中自行验证 W/A/S/D、摄像机旋转后的移动方向以及 GameMode 配置。本次不安排 PIE 验证。

## 按住蹲伏

在 IMC_Default 将数字输入 IA_Crouch 映射到左 Ctrl，在 BP_TpsCharacter 配置 Crouch Action。按下调用 Crouch，松开或取消调用 UnCrouch。移动组件处理本地预测、服务器校验及胶囊调整。动画读取角色的 bIsCrouched，在 IdleRun 内混合 EpicCharacter_CrouchWalk_2D。持枪使用独立状态机和全身动画。

MultiTPSEditor Win64 Development 编译通过。作者已反馈基础蹲伏正常，低顶和延迟等专项场景未单独确认。详见[蹲伏实现和低顶验收](Notes/CharacterCrouch.md)。

## 持枪瞄准

角色通过输入编号 1 激活 GA_Aim，松键事件结束持续能力。State.Aiming 控制瞄准姿势和本地视野，只有本地玩家的 FollowCamera 在过渡期间插值。瞄准视野默认 65°，插值速度默认 15。退出恢复普通视野，持枪期间站立和蹲伏始终跟随控制器水平朝向。

服务器装备成功及客户端 OnRep_EquippedWeapon 均调用 UpdateWeaponRotationMode。动画继续按角色朝向计算 Direction。MultiTPSEditor Win64 Development 编译通过，作者已确认持枪转向正常。持枪移动动画配置见[接线和验收](Notes/GASAim.md#持枪方向移动)。详见[按住瞄准与本地预测](Notes/GASAim.md)。

共享原生标签在 `TpsGameplayTags` 中统一声明和定义。参见 [C++ namespace 速记](Notes/CppNamespace.md)。当前仍使用数字输入编号，后续扩展可参考 [Aura 输入标签与 Lyra 能力激活策略](Notes/GASInputArchitecture.md)。

## 持枪上下瞄准

作者已完成站立、蹲伏和瞄准方向移动。2026-12-25 作者确认持枪 Aim Offset 1D 已实现并测试成功。普通持枪与举枪在各自状态内叠加 Pitch，复用角色视角同步。见 [接线与验收](Notes/AimOffset.md) 和 [项目完成后的优化清单](Notes/AimOffset.md#项目完成后再评估的动画优化)。

## 步枪单发与自动射击

单发使用数字输入 2，服务器授予 GA_Fire。失去控制时清理瞄准与开火。GA 通过角色查询蒙太奇与标签，GameplayCue.Weapon.Fire.Rifle 通过角色查询网格和枪口挂点。 见 [开火配置和多人验收](Notes/GASFire.md)。C++ 编译通过。2026-12-27 作者确认客户端与服务器均可见单发开火特效。

BP_ProjectileWeapon 的 Automatic 默认关闭，步枪开启后按 Fire Rate RPM 调度，每发间隔为 60 / RPM。拥有客户端逐发预测，服务器通过 [GA_Fire 激活条件](Notes/GASFire.md#8-蓝图连线概要) 检查射速。单次能力启动蒙太奇后立即结束。自动射击已通过 Editor 编译，作者确认方案一已完成。多人射速、延迟与断控专项未逐项反馈。
