# GAS 交互能力接入

`ATpsCharacter` 持有可复制的 `UTpsAbilitySystemComponent`。服务器初始化角色信息并授予交互能力。玩家按下 E 后，通过 GAS 向服务器请求激活。服务器执行拾取能力并同步装备结果。

## 编辑器配置

1. 在 `IMC_Default` 确认 E 映射到 `IA_E-Pickup`。
2. 创建继承 TpsGameplayAbilityBase 的 GA_EquipWeapon，配置 Server Only、Client Or Server 和 Instanced Per Actor。按[节点说明](Notes/GASWeaponPickup.md)从 Avatar 获取角色，调用 Try Pickup Weapon，所有路径都接 End Ability。
3. 在 `BP_TpsCharacter` 的 Class Defaults 里，将 `Interact Action` 设为 `IA_E-Pickup`，`Interact Ability` 设为 `GA_EquipWeapon`。

## 持枪姿势

服务器挂接成功后写入角色的 EquippedWeapon。该引用复制给相关客户端，包括旁观该角色的玩家。ABP_TpsCharacter 在本地读取 Has Equipped Weapon，用 Idle_Rifle_Hip 覆盖上半身，保留 MainState 的下半身跑跳。详见[动画蓝图接线和验证](Notes/GASWeaponPickup.md#8-蓝图连线)。C++ 已编译，作者已反馈持枪姿势正常。

## 验收

UE 5.7 的 `MultiTPSEditor Win64 Development` 编译和链接通过。作者实测确认服务器端和客户端均能正常拾取武器。以下为验收清单，争抢、延迟和晚加入等场景仍待单独确认。 建议入口为 `BlasterMap` 和 `BP_TpsGameMode`。

- 单机空手靠近武器按 E，检查挂接和提示消失。持枪后不能再次拾取。
- 双玩家监听服务器分别由主机与远端拾取，验证双方看到相同挂接。新一局争抢同一把枪，仅一人成功。

详见[联网激活](Notes/GASInteractionActivation.md)及[拾取实现笔记](Notes/GASWeaponPickup.md)。
