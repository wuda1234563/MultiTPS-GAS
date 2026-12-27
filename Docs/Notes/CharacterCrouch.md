# 按住蹲伏与网络移动同步实现笔记

## 1. 学习目标
理解移动意图、实际碰撞状态和本地动画之间的关系。用 UE 5.7 内置的角色移动预测实现响应及时的多人蹲伏。

## 2. 需求与验收标准
按住蹲下，松开或取消时请求站起。低顶下保持蹲姿，移至开阔处后自动站起。空手和持枪都能蹲行，观察者看到相应角色的实际姿势。

## 3. 核心概念预习
bWantsToCrouch 是移动组件下一次更新时尝试满足的意图。bIsCrouched 是角色实际状态。低顶下松键时，前者为假而后者仍为真。动画必须读取后者。

## 4. 类型与职责设计
ATpsCharacter 绑定输入。UCharacterMovementComponent 负责移动预测、胶囊尺寸、速度和起身空间校验。ABP_TpsCharacter 读取本机角色副本的状态，驱动姿势。

## 5. 分步实现流程
1. 角色构造时设置 GetNavAgentPropertiesRef().bCanCrouch。沿用默认 Max Walk Speed Crouched 和 Crouched Half Height。
2. 声明角色默认值 CrouchAction。SetupPlayerInputComponent 将 Started 绑定 StartCrouching，将 Completed 和 Canceled 绑定 StopCrouching。
3. 两个回调分别调用 ACharacter 的 Crouch() 和 UnCrouch()。不直接设置胶囊尺寸、速度、bIsCrouched 或每帧查询按键。

## 6. GAS 运行时流程
普通蹲伏没有消耗、冷却和能力阻断需求。复用引擎移动流程，不新增 GA、Tag、Effect 或动画蒙太奇。已有 GA_EquipWeapon 保持独立。

## 7. 网络执行流程
本地玩家先预测移动。FSavedMove_Character 用 FLAG_WantsToCrouch 携带意图，服务器从移动数据还原意图并按自己的碰撞环境模拟。位置偏差由移动校正和重放流程处理。监听主机本地直接执行。其他玩家看到的模拟角色通过 COND_SimulatedOnly 接收 bIsCrouched，OnRep_IsCrouched 处理姿态和胶囊变化。无须额外服务器调用或广播。延迟下观察者可能稍晚看到切换，快速按放不保证每次过渡都可见。

## 8. 蓝图连线概要
- 在 ABP_TpsCharacter 初始化和更新共用的属性读取流程中，从缓存的角色读取 Is Crouched，写入本地布尔 bCrouchedPose。引用无效重置为 false 并重取角色。所有玩家都更新。
- 打开 MainState 内的 IdleRun 状态。在原地面移动姿势和该状态输出间插入 Blend Poses by Bool。False 接原 EpicCharacter_IdleRun_2D，True 接 EpicCharacter_CrouchWalk_2D，Speed 接现有水平速度，Active Value 接 bCrouchedPose。两向混合时间建议 0.15 秒。
- 保留原跳跃状态和后续持枪分层。只在地面替换基础姿势。若原持枪分支直接输出全身 Idle_Rifle_Hip，需要先改为以地面姿势为基础、spine_01 起混合上身，否则会覆盖蹲姿。

## 9. 配置清单
由作者创建 /Game/Input/Actions/IA_Crouch，类型 Digital (bool)。在 IMC_Default 映射 Left Ctrl，不加 Hold 或 Pressed 触发器。BP_TpsCharacter 的 Crouch Action 指向 IA_Crouch。检查移动组件 Can Crouch 已开启。新增角色变体需核对胶囊高度、蹲速、混合空间速度轴、骨架和按键映射。

## 10. 验证与调试
MultiTPSEditor Win64 Development 编译链接通过。作者已反馈基础蹲伏正常，低顶和延迟等专项场景未单独确认。在 BlasterMap 使用 BP_TpsGameMode，单机检查按住、松开和低顶起身。双人监听服务器由主机和远端分别空手及持枪蹲行，观察对方，检查按键取消、快速按放和延迟后的最终状态。断点放在 StartCrouching、StopCrouching、UCharacterMovementComponent::UnCrouch 和 ACharacter::OnRep_IsCrouched。角色已降高但动画站立时检查动画实例和全身覆盖。按一下立即站起时排查 Pressed 触发器。

## 11. 复盘与迁移
第一版保留引擎跳跃与空中移动规则。未调整镜头平滑和手部 IK。先验证默认蹲速和胶囊与模型匹配。未来若引入体力或技能限制，确保本地预测与服务器使用一致条件。

## 12. 可复用提示词
- 用 UE 内置移动预测实现按住蹲伏，并说明意图和真实状态分别在哪里读取。
- 检查新角色变体的输入、胶囊和动画分层是否匹配。
- 排查松键后低顶下的实际碰撞与动画姿势是否一致。
