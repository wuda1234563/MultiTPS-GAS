# GA_Aim 按住瞄准与本地预测实现笔记

## 1. 学习目标
通过右键瞄准学习持续能力、预测与拒绝、输入释放任务、标签事件和本地镜头。区别于拾取，瞄准效果要在松开按键时结束。

## 2. 需求与验收标准
持枪期间身体跟随控制器水平转向，按住右键时举枪，本地视野平滑缩小。松开、取消、服务器拒绝或失去控制后退出。空手无效。支持站姿、蹲姿和观察其他玩家。没有移动减速、开火、准星、枪口俯仰或独立瞄准移动动画。

## 3. 核心概念预习
- 拥有客户端是控制角色的玩家。它先预测激活来减少延迟感。服务器根据自己的角色状态决定能否瞄准。
- 预测键把一次本地激活与服务器响应对应起来。服务器拒绝时 GAS 结束预测能力，标签移除事件恢复表现。
- State.Aiming 是能力持续期间角色持有的标签。其他相关客户端按标签显示姿势，无须运行对方的能力或接收对方的视野角。

## 4. 类型与职责设计
ATpsCharacter 负责输入、授予、查询、转向和镜头。角色上的 UTpsAbilitySystemComponent 管理能力条目和标签。GA_Aim 蓝图负责检查持枪和等待松键。ABP_TpsCharacter 读取每个角色自己的状态。已有 GA_EquipWeapon 与蹲伏流程不变。

## 5. 分步实现流程
1. 在 Public/GameplayTags/TpsGameplayTags.h 公开声明 TpsGameplayTags::State_Aiming，在 Private/GameplayTags/TpsGameplayTags.cpp 唯一定义并注册 State.Aiming。角色通过同一标识注册、解绑和查询标签，TpsCharacter.cpp 继续保留瞄准输入编号 1。该编号连接能力条目和输入回调，具体按键由增强输入映射决定。
2. InitializeAbilitySystem 在服务器按能力类查重并授予等级 1 的 AimAbility。角色被接管或初始化多次时不会重复授予。
3. BeginPlay 记录原始镜头视野，注册一次标签事件，已存在的标签也能触发初始回调。EndPlay 解除绑定。
4. 构造时初始化空手转向。服务器 TryPickupWeapon 写入 EquippedWeapon 后立即调用 UpdateWeaponRotationMode，客户端收到武器引用时由 OnRep_EquippedWeapon 调用同一函数。持枪开启 bUseControllerRotationYaw 并关闭 bOrientRotationToMovement。OnAimTagChanged 不再切换转向。仅本地角色设置视野目标，Tick 只在过渡期间插值。
5. 失去控制时清除按下标志、取消活动实例并重置镜头。服务器在移交所有权前取消，原客户端在控制器清空时也可清理预测。

## 6. GAS 运行时流程
- Started → StartAiming → 本地检查 HasEquippedWeapon → AbilityLocalInputPressed(1)。组件设置条目的 InputPressed 并尝试激活。
- Completed 或 Canceled → StopAiming → AbilityLocalInputReleased(1)。即便武器已失效也发送释放。Wait Input Release 监听这个事件，On Release 连接 End Ability。
- 空手按下后再拾枪不会自动瞄准，需要重新按下。持续期间不重复激活。保持可取消，关闭 Retrigger Instanced Ability。无额外消耗、冷却、阻断标签、属性、GameplayEffect 或 GameplayCue。

## 7. 网络执行流程
本地预检只能改善操作反馈。服务器收到 GAS 内置可靠激活请求时也会执行 GA 的 CanActivateAbility，所以必须完成下面的蓝图检查。客户端只请求能力，不传持枪结果。松键任务使用 GAS 的可靠输入事件及本次激活的预测键。主机本地可直接执行。UE 5.7 默认开启 Replicate Activation Owned Tags，服务器向相关客户端复制标签。持枪引用、标签和旋转可能分批到达，动画只在持枪分支读取瞄准结果。状态延迟时不保证旁观者看到每次短按。

## 8. 蓝图连线概要
1. 在 /Game/Input/Actions 新建 IA_Aim，类型 Digital (bool)。IMC_Default 映射 Right Mouse Button，不加 Pressed 或 Hold 触发器。
2. 在 /Game/Blueprints/ASC/GA 创建继承 TpsGameplayAbilityBase 的 GA_Aim。按第 9 节设置类默认值。
3. 覆写 CanActivateAbility。把输入 Actor Info 拆分或接 Break Gameplay Ability Actor Info，Avatar Actor 接 Cast To TpsCharacter。成功时将 Has Equipped Weapon 的结果接返回值，转换失败返回 false。这里使用传入的 Actor Info，不通过玩家索引取角色。
4. Event ActivateAbility → Wait Input Release（勾选 Test Already Released）→ On Release → End Ability。按住期间保持等待。不要再次手动增删 State.Aiming。
5. BP_TpsCharacter 类默认值指定 Aim Action 和 Aim Ability。保留拾取和蹲伏配置。
6. ABP_TpsCharacter 在初始化和更新共用的数据读取函数内从缓存角色读取 Is Aiming，写入本地布尔 bIsAiming。角色无效时重置为 false。所有角色都更新，不按本地控制过滤。
7. 只改持枪姿势输入。站姿用 Blend Poses by Bool 在 Idle_Rifle_Hip 和 Idle_Rifle_Ironsights 之间切换，蹲姿用同一布尔在 Crouch_Idle_Rifle_Hip 和 Crouch_Idle_Rifle_Ironsights 之间切换。False 接 Hip，True 接 Ironsights，序列循环，双向混合建议 0.15 秒。保留原有下半身移动、跳跃与蹲伏选择。

## 9. 配置清单
- GA_Aim 使用 Local Predicted、Client Or Server、Instanced Per Actor。Activation Owned Tags 添加 State.Aiming。保留 Replicate Input Directly 关闭，使用 Wait Input Release。项目设置确认 Replicate Activation Owned Tags 已开启。
- BP_TpsCharacter 的 Aim Field Of View 默认 65°，应低于普通视野。Aim Interp Speed 默认 15，数值越大过渡越快。角色移动速度不变。
- 新增武器变体时核对动画骨架、持枪挂点、原始视野和标签复用。另一种输入能力应分配不同编号。无需新增蒙太奇、特效、音效或数据资产。

## 10. 验证与调试
UE 5.7 MultiTPSEditor Win64 Development 已编译链接通过。2026-12-24 作者确认基础瞄准正常。后续持枪转向调整通过 MultiTPSEditor Win64 Development 编译，作者已确认持枪转向测试成功。以下为回归清单，未逐项确认延迟、拒绝预测与换控制器等专项场景。测试入口为 BlasterMap、BP_TpsGameMode 和 BP_Weapon。
- 单机空手按右键应无效。拾取后按住、松开、移动及切换蹲姿，检查朝向、两套姿势和视野恢复。
- 双玩家监听服务器轮流瞄准。双方看到对应角色举枪，只有操作者镜头缩放。第三位玩家晚加入时核对持续姿势。
- 开启网络延迟模拟，连续短按后松开，检查最终标签计数归零。测试取消和换控制器后镜头恢复。
- 仅在测试时可在 CanActivateAbility 持枪检查成功后临时让远端玩家在服务器一侧返回 false，测试结束撤掉该判断。远端预测应被撤销，旁观者不应进入瞄准。
- showdebug abilitysystem 检查能力和标签。断点依次检查 StartAiming、GA 的 CanActivateAbility、OnAimTagChanged、StopAiming、On Release。松键不退出先看编号和任务，旁观者无动作先检查标签复制和动画读取。未创建 GA 或未配置类默认值时没有可激活条目。

### 持枪转向回归（基础通过，延迟与晚加入未单独确认）

BlasterMap 使用 BP_TpsGameMode 和 BP_Weapon。监听主机与远端客户端轮流拾取，保持视角不动按 A、D、S。空手随移动转身，持枪站立和蹲伏时身体朝前，左右横移和后退。移动中按住、松开右键，仅操作者镜头缩放，双方看到的身体朝向不因松键改变。加延迟重复拾取和瞄准，晚加入观察已有持枪角色。服务器断点 TryPickupWeapon，客户端断点 OnRep_EquippedWeapon，检查两个转向开关。客户端等待装备确认，不预测切换。其他玩家的朝向来自角色移动同步，无新增网络请求。

ABP_TpsCharacter 用 Calculate Direction(Velocity, Actor Rotation) 更新 Direction。站立 EquippedIdleRun 在 Speed > 3 时使用 BS1D_WeaponEquipped，蹲伏方向动画已由作者完成。无需新增资产、输入或标签。未来卸枪清空引用时服务器也要刷新转向。

### 持枪方向移动

作者已确认持枪方向移动动画完成，延迟等专项用例未逐项反馈。沿用持枪状态机，bCrouchedPose 为真进入 CrouchIdleRun，起身返回 EquippedIdleRun。各端按角色副本的 Direction 播放全身动画，不新增复制变量。复用现有 Speed > 3 切换待机和移动，两个分支各用 Is Aiming 选择姿势。保持空手分支不变。

在 Content/Assets/Animations 下按 -180、-90、0、90、180 放置 Bwd、Lt、Fwd、Rt、Bwd。所有播放器循环，沿用 Direction 轴和首尾环绕。下表星号替换为方向。

| 状态 | 普通移动 | 瞄准移动 |
|---|---|---|
| EquippedIdleRun | BS1D_WeaponEquipped | BS1D_AimWalk，Walk_*_Rifle_Ironsights |
| CrouchIdleRun | 核对 BS1D_EquippedCrouchWalk，Crouch_Walk_*_Rifle_Hip | BS1D_AimCrouchWalk，Crouch_Walk_*_Rifle_Ironsights |

沿用上面的双人地图。双方轮流横移、倒退、按住瞄准切换蹲姿，观察举枪是否保持、停步是否回到对应待机。动画蓝图调试实例查看 Direction、Speed、Is Aiming 和当前状态。若滑步，先核对实际速度与动画步幅。本次不改变移动速度。

## 11. 复盘与迁移
持续状态由能力生命周期管理。装备决定转向，标签事件触发视野过渡。复用装备引用可避免瞄准取消或复制先后改变转向。旧版站立移动共用全身动画，新增瞄准分支用于保持举枪。将来加入死亡或卸枪流程时，应在对应事件中取消瞄准。枪口上下跟随视线需要匹配当前骨架的 Aim Offset。

### 原生标签维护与回归

新增共享标签时先选稳定的蓝图路径，再在 TpsGameplayTags 命名空间中用 UE_DECLARE_GAMEPLAY_TAG_EXTERN 声明、UE_DEFINE_GAMEPLAY_TAG_COMMENT 定义一次。使用处包含 GameplayTags/TpsGameplayTags.h。漏定义会导致链接失败，重复定义会发生符号冲突。不要在配置文件中重复注册同一路径。命名空间只组织名称，标签注册和角色持有标签是两件事。

本次迁移已通过 UE 5.7 MultiTPSEditor Win64 Development 编译和链接。作者已确认基本瞄准流程正常。迁移后如需排查，在 BlasterMap 核对按住和释放时的标签、姿势和本地视野。数字 InputID 和输入绑定保留，Aura 与 Lyra 的方案仅作后续参考。

## 12. 可复用提示词
- 用持续预测能力实现按住输入，说明本地预检、服务器校验、松键和取消路径。
- 为另一种武器增加瞄准动画，保留移动姿势与网络状态来源。
- 排查远端玩家松键后镜头仍缩放，分别检查输入事件、预测键、能力结束和标签计数。
