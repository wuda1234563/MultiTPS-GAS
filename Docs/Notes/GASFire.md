# GAS 步枪单发、自动射击与开火表现

## 1. 学习目标
左键控制射击意图，每发独立预测激活一次 GA_Fire。用能力系统组件（ASC）同步角色蒙太奇，用 GameplayCue（GAS 的表现通知）同步枪械动作、枪口火焰和枪声。两者共用一次能力激活，不额外广播。

## 2. 需求与验收标准
空手无效。半自动单击一发，全自动按住连续射击，松开停止后续请求。两种模式共用射速限制，反复按键不能清空间隔。保留移动、瞄准与蹲姿。无弹丸、伤害、弹药、抛壳和镜头后坐力。

## 3. 核心概念预习
操作玩家只请求激活，服务器用自己的角色和装备再次检查。客户端先播放表现，GAS 使用预测键标识同一次操作，让服务器确认时跳过本机已预测的提示。观察者收到服务器的蒙太奇和一次性提示。拒绝激活可以停止预测蒙太奇，已发出的枪声和瞬时火焰无法撤回。

## 4. 类型与职责设计
ATpsCharacter 管输入、能力授予和四个只读查询。ATPSWeapon 保存角色腰射与瞄准蒙太奇、FireCueTag 和枪口挂点。ATpsProjectileWeapon 继承配置。GA 和 GC 只查询角色，不取得武器对象。GC 播放武器动画，动画通知按帧触发火焰和枪声。ATpsProjectileActor 只有 CollisionBox 根组件，关闭 Tick、碰撞和重叠，不放置或生成。

## 5. 分步实现流程
1. 使用编译后的编辑器。为 SK_EpicCharacter_Skeleton 在 Anim Slot Manager 的 DefaultGroup 新增 WeaponFire。用 Fire_Rifle_Hip 与 Fire_Rifle_Ironsights 分别创建 AM_Fire_Hip、AM_Fire_IronSights。保留源动画的 Mesh Space Additive，两者轨道都选 DefaultGroup.WeaponFire，单次播放，淡入和淡出各从 0.05 秒开始。
2. ABP_TpsCharacter 顶层 AnimGraph 中，将包含各自 Aim Offset 的外层 Equipped 状态机输出接 Slot WeaponFire，再接回原持枪分支。只插一个 Slot，保留空手和状态内的移动、瞄准偏移。不要再叠一次 Apply Additive。编译并保存骨架、蒙太奇与动画蓝图。
3. 以 TpsProjectileWeapon 为父类创建 BP_ProjectileWeapon。参照 BP_Weapon 复制网格、变换、拾取球半径、提示控件和挂接配置，原蓝图保留。配置第 9 节资产。无需创建投射物蓝图。
4. 创建 GC_WeaponFire_Rifle、GA_Fire 并按第 8 节接线。创建 Digital Bool 类型 IA_Fire，在 IMC_Default 中映射鼠标左键，不加重复触发器。BP_TpsCharacter 默认值 Fire Action 选 IA_Fire，Fire Ability 选 GA_Fire。保留瞄准、拾取输入与原有映射上下文。

## 6. GAS 运行时流程
服务器在 InitializeAbilitySystem 中按类查重并授予 FireAbility，编号 2。IA_Fire 仍用 Started、Completed、Canceled。首发到期立即请求，半自动在间隔内点按不排队。全自动按住时本地角色用单次 Timer 调度下一发，回调检查控制权和原武器弱引用，沿用 AbilityLocalInputPressed。每次都重新选腰射或举枪。松键停止定时器并释放输入，当前动作允许播完。失控、换枪或武器失效后不再请求，EndPlay 清理定时器和提交委托。

每发必须走同步 Commit Ability。ASC 的 AbilityCommittedCallbacks 由角色监听，只为配置的 FireAbility 更新 NextFireTime。不要再从蓝图手动记时。失败不消耗间隔，仍按住时按武器间隔重试。冷却时间存在角色本机副本，不复制时间戳。

## 7. 网络执行流程
GA_Fire 在本地和服务器分别选择装备与蒙太奇。服务器不接受客户端传入的武器选择。蒙太奇由 PlayMontageAndWait 经 ASC 同步。一次性 Cue 必须在激活的同一预测窗口内调用，不能放到延迟、动画通知或任务结束后。回传去重可查引擎 AbilitySystemComponent.cpp 的 NetMulticast_InvokeGameplayCueExecuted_WithParams_Implementation。

监听主机也要播放表现，不用 Has Authority 过滤 Cue。提示可能丢包或早于装备引用到达，引用无效时跳过，不补播。客户端松键后已在途的请求仍可能抵达。当前阶段只验证表现。

服务器通过 GA_Fire 的 CanActivateAbility 调用 CanFireCurrentWeapon，使用自己的时间和武器配置。远端允许最多提前 min(20 ms, 间隔 × 20%)，提前量计入下一发，长期不能靠提前请求提高频率。迟到不超过一帧且不超过间隔的四分之一时保留原节奏，更长停顿从当前时刻重新计时，不积攒多发。客户端预测失败时不回退本地间隔，可能少一发。升级实弹前独立验证弹药和命中。

## 8. 蓝图连线概要
### GC_WeaponFire_Rifle
1. 在 /Game/Blueprints/ASC/GC 创建 GameplayCueNotify_Static 蓝图，标签选 GameplayCue.Weapon.Fire.Rifle。静态 Cue 不保存每次调用的角色或网格引用。
2. OnExecute 将 My Target 转为 TpsCharacter，检查角色的开火标签和 Get Current Weapon Mesh。跳过专用服务器及无效引用。
3. 在武器网格上 Play Animation 播放 Fire_Rifle_W，关闭循环。保留序列里的两个 Anim Notify，不在 GC 中重复播放火焰或声音。
4. 通知依赖动画更新。若画面外枪声缺失，先检查网格更新策略和声音衰减。

### GA_Fire
1. 以 TpsGameplayAbilityBase 为父类。Local Predicted、Instanced Per Actor、Client Or Server，关闭 Retrigger Instanced Ability 和 Replicate Input Directly。不设置 Cost、Cooldown、阻断和取消瞄准的标签。
2. CanActivateAbility 将传入 Actor Info 的 Avatar Actor 转 TpsCharacter。返回值为 Can Fire Current Weapon AND Is Valid(Get Current Fire Montage) AND Is Gameplay Tag Valid(Get Current Fire Cue Tag)。转换失败返回 false。新增条件必须放在此处，保证服务器也执行。
3. Event ActivateAbility 用 Get Avatar Actor from Actor Info 取当前角色，再次查询并保存本次蒙太奇和标签，检查有效后 Commit Ability。转换、检查或提交失败立即 End Ability。
4. 成功后直接调用 Execute GameplayCue On Owner，Gameplay Cue Tag 接保存的标签，Context 留默认。不传武器引用，不通过动画通知重复播放。只在当前激活的同步执行链调用一次。
5. Execute GameplayCue 后接 Play Montage and Wait，Rate 1，取消 Stop When Ability Ends。最上方立即执行输出接 End Ability，断开 Completed、Interrupted、Cancelled 的旧结束连线。若节点不显示立即输出，使用 Sequence，Then 0 启动蒙太奇任务，Then 1 执行 End Ability，二选一。保留提交失败等早退分支。每次激活立即结束，动画继续播放，下次可重启。不要等动画结束或松键。

## 9. 配置清单
| BP_ProjectileWeapon 属性 | 资产或值 |
|---|---|
| Automatic / Fire Rate RPM | 步枪勾选 / 600，每发 0.1 秒。基类默认关闭全自动，半自动也限速 |
| Weapon Mesh / Pickup Widget | Assault_Rifle_A / WBP_PickupWeapon |
| Fire Hip Montage / Fire Aim Montage | AM_Fire_Hip / AM_Fire_IronSights |
| Fire Cue Tag | GameplayCue.Weapon.Fire.Rifle，需手动选择 |
| Muzzle Socket Name | MuzzleFlash，位于武器网格 |

| 表现来源 | 资产 |
|---|---|
| GC 播放的武器动画 | Fire_Rifle_W |
| 序列通知 | P_AssaultRifle_MuzzleFlash |
| 序列通知 | RifleA_Fire_Cue |

相同表现可复用此 Cue。不同表现增加原生子标签和对应 GC，武器选择该标签，GA 不变。Play Animation 会切换到单节点播放模式，适合当前没有独立枪械动画蓝图的步枪。

## 10. 验证与调试
2026-12-27 作者确认单发已完成，客户端与服务器均看到了开火特效。以下为 BlasterMap、BP_TpsGameMode、BP_ProjectileWeapon 双人监听服务器回归清单。延迟、画面外声音及中断等专项未逐项确认。 自动射击的 MultiTPSEditor Win64 Development 编译通过。独立时间序列模型检查了正常节奏、连点、密集请求、提前量和卡顿。作者确认自动射击方案一已完成。双端持续射速、延迟和断控专项未逐项反馈。

| 操作 | 预期 |
|---|---|
| 空手、半自动、全自动 | 空手无效。关闭 Automatic 后按住仅首发。开启后按住 3 秒，600 RPM 约 30 次提交，松开不再请求。改 300 RPM 约减半 |
| 腰射、按住右键、移动、蹲伏、上下看 | 对应角色蒙太奇叠加在原姿势上，枪械动画、火焰和枪声各一次 |
| 双端模拟延迟、反复快速点按、短时卡顿 | 记录服务器 OnAbilityCommitted 的时间和次数，持续速率受限，不卡顿补发。预测确认不重复播放，核对观察端火焰与枪声 |
| 持续开火时切换瞄准、失去控制或销毁武器 | 下一发重新选择蒙太奇，失控或失去武器后停止请求，重获控制须重新按键 |
| 测试时临时令远端在服务器的激活检查失败 | 观察者不播放，预测蒙太奇停止，不生成投射物。测完撤销临时条件 |
| 检查场景与画面外开火 | 无投射物、伤害或弹药变化。检查动画通知挂点和空间声音衰减 |

断点顺序为 StartFire、RequestFireShot、CanFireCurrentWeapon、GA_Fire 的 Commit Ability、OnAbilityCommitted、GC_WeaponFire_Rifle 的 OnExecute、StopFire。showdebug abilitysystem 查授予与激活。若射速被约 0.233 秒的动画长度限制，检查能力是否立即结束。若声音丢失，检查高射速重播是否越过通知帧。

## 11. 复盘与迁移
当前依赖角色收到通知时的装备，适合现有单武器流程。将来支持同类型快速换枪时应核对开火时的装备身份。一次性表现不能作为发射成功凭据。后续由服务器独立确认射击结果。公开仓库不包含 GA、GC、蒙太奇和武器蓝图，需按本文配置。每发独立激活便于预测去重，但会增加网络调用。实际频率受帧率、网络抖动及 GAS 表现同步影响，不能只按声音计数。暂未校验远端玩家物理按键状态。

## 12. 可复用提示词
为新武器配置自动或半自动和每分钟射速，复用数字输入 2、单次预测能力及服务器间隔检查，验证不同射速、快速松按、切换瞄准、断控、延迟和卡顿。
