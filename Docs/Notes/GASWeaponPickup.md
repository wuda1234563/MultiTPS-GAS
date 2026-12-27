# 按 E 拾取武器 GA_EquipWeapon 实现笔记

## 1. 学习目标
把能力激活请求、服务器装备和玩家看到的结果分开。按同一思路可实现拾取道具。

## 2. 需求与验收标准
空手按 E 拾取范围内最近的地面武器。主机、远端拥有者和旁观玩家看到同一把枪跟随同一角色。持枪后不换枪，不再显示其他拾取提示。

## 3. 核心概念
拥有客户端是控制这个角色的玩家。服务器有权确认装备。延迟可能使玩家看到过期提示，所以服务器用收到请求时的重叠重新判断。监听主机同时是服务器和本地玩家。

## 4. 类型与职责
GA 负责开始和结束动作。角色保存单武器限制与挂点。玩家控制器维护个人候选列表。武器保存自身状态并负责挂接。能力结束后装备仍然存在。

## 5. 分步实现
1. 武器构造默认 EWS_Max，服务器 BeginPlay 设 EWS_Initial 并启用 AreaSphere。
2. 角色 TryPickupWeapon 检查服务器权限和空手条件。控制器 FindNearestPickupWeapon 逐个检查武器有效性、状态和胶囊重叠，按距离平方选择最近者。
3. 武器 TryEquip 再检查状态、重叠和挂点，使用 SnapToTargetNotIncludingScale 把根组件挂到角色 Mesh。失败时保持原状态。
4. 成功才设 EWS_Equipped 和 Owner，移除各玩家对这把枪的提示并关闭球。角色记录 EquippedWeapon，控制器 ClearPickupRange 清空该玩家剩余提示。

## 6. GAS 运行时流程
服务器授予交互能力。E 的 Started 触发 TryActivateAbilityByClass。远端通过能力系统组件内置的服务器远程调用请求激活，不提交武器指针。主机可直接激活。无消耗、冷却和预测，当前无需 CommitAbility。转换失败、拾取失败和成功均要结束能力。

## 7. 网络执行流程
- 角色的 EquippedWeapon 由服务器在挂接成功后赋值，使用 DOREPLIFETIME 复制给所有相关客户端。Transient 排除持久化保存，Replicated 启用网络复制。蓝图只读查询 HasEquippedWeapon 检查引用有效性，不需要额外复制布尔值或使用 OnRep。WeaponState 用 DOREPLIFETIME 复制给相关客户端。
- UE 5.7 的 AActor::GatherCurrentMovement 在根组件有父级时也收集挂接关系。当前武器根组件没有单独开启组件复制，由引擎同步父组件、挂点和偏移。无需客户端再挂一次。
- WeaponsInPickupRange 只复制给拥有者。远端通过 OnRep 对比新旧列表，主机本地直接更新。状态、列表和挂接可能分批到达，不能假设先后顺序。
- 同枪争抢时先成功者改变武器状态，后续请求无法再拿这把枪。若范围还有其他枪，后来的玩家可能拿到另一把。

## 8. 蓝图连线
在 /Game/Blueprints/ASC/GA 创建继承 TpsGameplayAbilityBase 的 GA_EquipWeapon。Event ActivateAbility → Cast To TpsCharacter → Try Pickup Weapon → End Ability。Object 接 Get Avatar Actor from Actor Info，Target 接 As TpsCharacter。Cast Failed 也接 End Ability。不要用玩家索引 0 取角色。

### 拾取后上半身持枪（作者在编辑器中配置）

1. 在 ABP_TpsCharacter 新建本地布尔变量 bWeaponEquipped，默认 false。沿用 Event Blueprint Update Animation 和现有角色转换，保留 Speed、IsFalling 更新。Try Get Pawn Owner → Cast To TpsCharacter，成功时将 Has Equipped Weapon 的结果写入变量，引用无效或转换失败时重置为 false。不要按 Is Locally Controlled 过滤，确保旁观者也更新。
2. AnimGraph 中将 MainState 接 Save Cached Pose，命名 Locomotion。用两个 Use Cached Pose 分别接 Blend Poses by Bool 的 False Pose 和 Layered Blend Per Bone 的 Base Pose。
3. Idle_Rifle_Hip 启用 Loop Animation，接分层节点的 Blend Poses 0，权重 1。Layer Setup 第 0 层添加 Branch Filter，从 spine_01 开始，Blend Depth 为 1，开启 Mesh Space Rotation Blend。下半身继续使用原有跑跳。
4. 分层结果接 True Pose，Active Value 接 bWeaponEquipped。两个方向的 Blend Time 均设 0.2 秒，输出接现有 DefaultSlot，再接 Output Pose。保留原有状态机。
5. 新增同类步枪时核对 SK_EpicCharacter_Skeleton、握把和右手 Socket。当前未处理左手 IK、瞄准或装备蒙太奇。不同握姿的武器需要单独选择动画。

## 9. 配置清单
- GA 设置 Server Only、Client Or Server、Instanced Per Actor。无需额外 Tag、Effect、属性、Cue、Task、蒙太奇、音效或数据资产。
- BP_TpsCharacter 设置 Interact Action 为 IA_E-Pickup，Interact Ability 为 GA_EquipWeapon，Weapon Socket Name 为 RightHandSocket。检查 IMC_Default 绑定 E 和实际骨架握持位置。
- BP_Weapon 设置骨骼模型和提示控件，保留 Actor 复制，球体运行时仅服务器开启。

## 10. 验证与调试
MultiTPSEditor Win64 Development 编译链接通过。作者实测确认服务器端和客户端均能正常拾取武器。以下为验收清单，争抢、延迟和晚加入等场景仍待单独确认。BlasterMap 使用 BP_TpsGameMode，放置 BP_Weapon。单机验证空手、越界、缺挂点、连按及最近选择。双人监听服务器分别由主机和远端拾取，再用新一局抢同一把枪。加延迟后检查重复按键和晚加入。断点依次放在 ActivateInteractAbility、TryPickupWeapon、TryEquip、OnRep_WeaponsInPickupRange。客户端看到枪但朝向错误时调整 Socket。

持枪姿势的 C++ 已通过 MultiTPSEditor Win64 Development 编译和链接，作者已反馈持枪姿势正常，晚加入等专项场景未单独确认。使用上面的地图和模式，空手及范围外按 E 应保持原姿势。主机与远端分别拾取，双方都应看到对应角色上半身平滑持枪，下半身仍能跑跳。晚加入者应直接看到当前持枪状态。检查 TryPickupWeapon 赋值、各端 EquippedWeapon 和动画调试实例中的 bWeaponEquipped。网络引用与挂接可能分批到达，引用暂未解析时下次动画更新会再查询。若布尔值正确而姿势未变，检查分层权重和骨骼过滤。

## 11. 复盘与迁移
当前只有一条玩家拾取武器的路径，保留直接调用。若不同角色需要共用拾取能力，可抽取拾取者接口。若 E 还要开门或捡弹药，可抽取目标交互接口。接口调用本身不跨网络，结果仍由服务器确认并复制。

当前只支持地面初始武器。未实现丢弃、换枪、死亡或断线后的武器处置。增加冷却或消耗前应把目标校验与执行拆开，确认提交条件后再执行。动画实例根据角色引用推导持续姿势，无需重放已经结束的能力。

## 12. 可复用提示词
- 用服务器权威 GA 实现按键拾取，分开说明请求、校验、状态复制与个人提示。
- 将单武器规则扩展为换枪，先列出旧武器和新武器的失败处理。
- 主机正常而远端看不到枪时，逐项排查授予、激活、目标、挂接复制和相关性。
