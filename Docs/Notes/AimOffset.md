# 持枪上下瞄准 Aim Offset 1D

## 1. 学习目标
2026-12-25 作者确认简化版 Aim Offset 已实现并测试成功。重点是网格体空间叠加、按状态选择姿势和复用远端视角同步。

## 2. 需求与验收标准
持枪时上下看，枪和上身随视角俯仰。水平时保持原姿势，蹲伏、步态和空手动画不变。ATpsCharacter::UpdateWeaponRotationMode 已让持枪角色跟随控制器水平转向，省略左右扭身和原地转身。此功能只改变姿势，不决定命中。

## 3. 核心概念预习
样本的 Base Pose 是计算偏移的参考，同组统一以水平正前姿势为基准。中心样本相对它的偏移为零。运行时节点的 Base Pose 是正在播放的移动姿势。Mesh Space 以网格体空间表达旋转偏移，便于蹲伏和站立共用。

## 4. 类型与职责设计
角色继续管理转向，GA_Aim 管理 State.Aiming，ABP_TpsCharacter 在每个动画实例中计算 AimPitch 并混合姿势。沿用 SK_EpicCharacter_Skeleton，不改 C++、输入、能力或复制声明。

## 5. 分步实现流程
1. 在 /Game/Assets/Animations/AimOffset 下查看 Aim_Space_Hip 和 AO_Ironsights/Aim_Space_Ironsights。复做时可从第 0、30、60 帧附近寻找正前、抬枪和压枪姿势，避免截取过渡帧。实际截帧编号未记录。
2. 暂停在目标帧，选择 Create Asset → Create Animation → Current Pose，保存单帧动画序列。先完成 Hip 一组，中心预览正确后再处理 Ironsights。保留两条源序列为普通动画。
3. 每组三个样本使用 Mesh Space。复做时可用 Selected animation frame，指定同组独立的非叠加中心单帧动画第 0 帧，或指定原始序列的中心帧。现有资产引用见第 9 节。
4. 创建 Aim Offset 1D 资产，按第 9 节摆放样本。预览时分别用 Idle_Rifle_Hip、Idle_Rifle_Ironsights 作预览基础姿势，先检查 0° 和正负端点。

## 6. GAS 运行时流程
右键触发 GA_Aim。标签存在时 Is Aiming 为真，选举枪偏移。松键、取消或预测被拒绝后回到普通持枪偏移。两种姿势都读取俯仰角，切换时不清零。空手绕过整个持枪分支。

## 7. 网络执行流程
操作玩家从自己的视角立即获得俯仰。服务器通过已有移动流程获得视角，向拥有者之外的相关客户端同步 RemoteViewPitch16。远端角色通常没有本地控制器，APawn::GetBaseAimRotation 使用同步的俯仰值。各端按本机角色副本计算，不按 Is Locally Controlled 过滤，不发送额外远程调用。延迟会使观察者稍晚看到变化。姿势不参与服务器命中校验。

## 8. 蓝图连线概要
- 公共更新函数增加 Float AimPitch，默认 0。缓存角色有效时，白色执行线经过 Get Base Aim Rotation（Target 为缓存角色）到 Set AimPitch。返回旋转 → Break Rotator 的 Pitch → Normalize Axis → Clamp Float(-90, 90) → Set AimPitch 的值。角色无效重置为 0。先规范化，315° 才会变成 -45°。
- 持枪子状态机已分开 IdleRun 与 AimingIdleRun。在各状态内将 Speed > 3 控制的 Blend Poses by Bool 输出接到对应 Aim Offset 的 Base Pose，Pitch 接 AimPitch，输出接 Result。IdleRun 用 AO_EquippedWeapon，AimingIdleRun 用 AO_Aim。
- 状态过渡已按 IsAiming 分流，无须在外层缓存姿势或重复混合，也无需 Apply Additive。蹲伏按相同姿势对应关系复用。保留原跳跃路径。

## 9. 配置清单
| 资产 | 下 | 中 | 上 | 样本参考 |
|---|---|---|---|---|
| AO_EquippedWeapon | AO_CenterDown | AO_CC | AO_CenterUp | 上下样本引用 AO_CC |
| AO_Aim | AO_Aim_CD | AO_Aim_CC | AO_Aim_CU | 三个样本均引用 AO_Aim_Pose |

轴名 Pitch，范围初设 -90 至 90，网格划分 2，关闭 Wrap Input，Smoothing Time 先用 0.1 秒。若源姿势实际幅度较小，轴端点和输入限制同步校准。无新增 Montage、音效、特效或数据资产。

## 10. 验证与调试
作者已确认基础效果通过，未逐项反馈多人、延迟或晚加入结果。以下为回归清单，专项场景待作者验证。BlasterMap 使用 BP_TpsGameMode、BP_Weapon，双人监听服务器，主机与远端轮流操作并互相观察。

| 操作 | 预期 |
|---|---|
| 空手上下看，拾取后平视 | 空手无偏移，持枪零角度不改变原姿势 |
| 持枪抬头低头，持续按住再松开右键 | 双方俯仰方向一致，普通与举枪过渡自然 |
| 横移、倒退、站蹲切换并保持俯仰 | 脚步及蹲姿保留，视角不跳回水平 |
| 加延迟反复按放，晚加入观察低头角色 | 姿势最终一致，低头无翻转 |

动画蓝图调试筛选器分别选操作者与观察者世界中的同一角色，查看 AimPitch 和 Is Aiming。远端异常先检查 Pawn.cpp 的 GetBaseAimRotation 和规范化顺序。中心姿势异常先核对参考帧。若骨盆明显漂移，再用 Layered Blend per Bone，以缓存移动姿势为基础，从 spine_01 混入偏移结果，复测脚步。

## 11. 复盘与迁移
当前只叠加 Pitch，持枪水平转向由角色控制。新武器若握姿不同，重新检查中心参考和枪口偏移。公开仓库不包含 Aim Offset、动画和动画蓝图。请使用自己的骨骼和动画按本篇步骤配置。

### 项目完成后再评估的动画优化

以下项目不影响简化版验收。优先观察原地转镜头和移动脚步，再按实际问题决定投入。

- [ ] 左右扭身与二维 Aim Offset。先让双脚在小角度转镜头时保持朝向，用瞄准方向相对下半身的角度驱动 Yaw。角色已跟随控制器旋转，避免直接叠加控制器的绝对角度。
- [ ] 原地转身（Turn In Place）。配合上一项评估根骨骼水平偏移和转身曲线。超过阈值时让双脚跟上，开始移动时平滑归零。主机和远端观察左右转身，确保枪口连续、双脚无明显滑动。
- [ ] 跑动倾斜（Lean）与步幅。用平滑后的转身角速度驱动倾斜，对比急转前后效果。检查瞄准行走、蹲伏与实际速度是否匹配，按需调整动画播放速率。
- [ ] 姿势细化。若极端俯仰影响骨盆，测试从 spine_01 分层。若副手脱离枪托或护木，再评估左手逆向运动学（IK）。复测站蹲、横移和瞄准切换。

## 12. 可复用提示词
为现有持枪移动接入 Pitch 叠加，先确认骨架、原始中心帧、方向样本和持枪分支，说明各端视角来源，验证零偏移、远端低头、切换瞄准与蹲伏步态。
