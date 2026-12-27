# 未来重构备忘｜Aura 的输入标签分发与 Lyra 的能力激活策略

> 状态：设计备忘，未实施。回看 MultiTPS 时先读第 1、4、6 节。本文综合 Aura 示例与 Lyra 的设计思路，伪代码需要按目标 UE 版本核对。

## 1. 学习目标与重构时机

现在按 E 通过 `TryActivateAbilityByClass` 请求拾取。瞄准使用数字 `InputID = 1` 和 `AbilityLocalInputPressed/Released`，让 `Wait Input Release` 收到松键事件。两种能力的输入都在 ATpsCharacter 中单独绑定。当前规模保留这套方案即可。

当新增一个普通技能也必须反复修改角色的输入变量、回调、授予代码，或者同一按键要随武器切换能力时，再考虑以下重构。先确认项目需要解决的是配置重复、动态授予还是输入语义变化。只改物理按键通常只需调整 IMC。

## 2. 需求与验收标准

- 增加普通输入型能力，只配置资产和标签即可，不为每个能力新增角色回调。
- 按住 E 只请求拾取一次。瞄准每次按下激活一次，松开即退出，即使快速按放也不残留。
- 空手按住右键再捡枪不应自动瞄准。需要持续重试的能力单独声明策略。
- 移动、视角、跳跃和蹲伏继续由现有角色移动逻辑处理。

## 3. 核心概念预习

| 概念 | 示例 | 回答的问题 |
|---|---|---|
| 物理按键与输入动作 | 右键 → IA_Aim | 玩家操作了什么 |
| 输入标签 | InputTag.Aim | 玩家表达了什么意图 |
| 能力条目 | GA_Aim 的 FGameplayAbilitySpec | 这名玩家被授予了什么 |
| 状态标签 | State.Aiming | 角色此刻是否正在瞄准 |
| 激活策略 | OnInputTriggered | 何时尝试启动 |
| 能力任务 | Wait Input Release | 已启动的能力何时结束 |

InputTag.Aim 作为能力条目的匹配信息，State.Aiming 由能力激活时授予角色。不要把输入标签长期挂在角色身上充当瞄准状态。

## 4. 类型与职责设计

```text
右键 → IMC_Default → IA_Aim → DA_InputConfig → InputTag.Aim
                                                    ↓ 精确匹配
服务器 → DA_AbilitySet → GiveAbility → GA_Aim 的 Spec（InputTag.Aim）
                                                    ↓
                                        按策略激活 → 等待释放
```

| 位置 | 建议职责 |
|---|---|
| UTpsInputConfig | 每行保存 InputAction、InputTag。客户端按配置批量绑定 |
| UTpsAbilitySet | 每行保存 AbilityClass、Level、可选 InputTag。服务器授予 |
| UTpsEnhancedInputComponent | 将增强输入事件连同绑定时附加的标签转发给角色 |
| UTpsAbilitySystemComponent | 通过标签匹配条目，维护输入状态，触发激活和任务事件 |
| UTpsGameplayAbilityBase | 提供可配置的激活策略，默认 OnInputTriggered |

DataAsset 负责存放策划配置，TArray 或 TMap 决定如何组织数据。初始化主要遍历时优先结构体数组。高频查找经分析确有瓶颈时，可为输入标签缓存能力句柄，动态授予和移除时同步更新。不要缓存可能随数组变化而失效的 Spec 指针。允许一对多时，单值 TMap 会丢失绑定。

## 5. 分步实现流程

1. 只注册实际使用的 InputTag。先用拾取和瞄准建立回归基线，保留原来的按键配置。
2. 服务器构造 Spec，授予前写入 `Spec.GetDynamicSpecSourceTags().AddTag(InputTag)`。UE 5.7 已弃用截图中的 DynamicAbilityTags 直接访问方式。非输入能力可以没有输入标签。
3. 本地将 Started、Completed 和 Canceled 分别接到按下及两种释放路径。使用自定义输入组件时，确保项目实际创建该组件。必要时先在现有组件上用辅助函数批量绑定。
4. ASC 遍历能力列表时加 `ABILITYLIST_SCOPE_LOCK()`，用 `HasTagExact` 匹配。收集句柄后再处理激活。确保不会同时保留旧 ID 回调与新绑定。
5. 先迁移拾取，再迁移瞄准。逐项验证后再移除旧路径，特别检查失去控制时按 InputID 查找能力的代码。

## 6. GAS 运行时流程

**Aura 示例的启发**　把按下、按住、松开收口到 ASC。截图中 Held 会对未激活的匹配项重试，适合部分持续输入。若瞬时能力执行完马上结束，下一帧仍按住就可能再次启动。

**Lyra 的启发**　把输入采集与激活策略分开。可以按帧汇总按下、持续和释放句柄，统一处理。按住的句柄跨帧保留，按下和释放只处理一次。Lyra 还有 OnSpawn 等非按键策略，本项目暂不需要。

| 能力 | 建议策略 | 生命周期 |
|---|---|---|
| GA_EquipWeapon | OnInputTriggered | 按下尝试一次，成功或失败都结束 |
| GA_Aim | OnInputTriggered | 按下激活一次，持续到释放或取消 |
| 允许松开前反复尝试的技能 | WhileInputActive | 按住且未激活时允许重试，仍需满足消耗和冷却 |

```text
Pressed   匹配 Spec，设置 InputPressed = true
          已激活 → 通知输入按下事件
          未激活且 OnInputTriggered → 加入本次待激活集合
Held      仅 WhileInputActive 且未激活 → 加入待激活集合
Activate  对去重后的句柄调用 TryActivateAbility
Released  移出按住集合，即便能力已结束也清除 InputPressed
          仍激活 → 通知输入释放事件
```

同帧快速点击也需处理释放。通知活动实例时调用 AbilitySpecInputPressed/Released，并确认只分发一次 InvokeReplicatedEvent。用当前 Spec.Handle 和本次激活实例的预测键匹配任务。Instanced Per Actor 可从活动主实例读取，不要无条件解引用 GetPrimaryInstance。多实例能力需单独定义输入归属。

## 7. 网络执行流程

服务器授予条目，拥有客户端收到条目后用标签定位句柄。其他客户端只需要相应玩法状态。匹配标签不能授予权限，服务器仍在 CanActivateAbility 和实际玩法入口检查条件。拾取保持 Server Only，瞄准保持 Local Predicted。

Wait Input Release 监听 ASC 的释放事件，不直接监听鼠标。预测客户端的任务用 GAS 可靠远程调用将释放事件关联到对应激活。保留 Test Already Released。服务器拒绝时撤销预测，取消能力时清理任务。失去控制、切换输入上下文、死亡或移除能力时清除按住集合和按下标志，防止自动重新激活。避免对远端瞬时能力每帧发送激活请求。

## 8. 蓝图连线概要

输入资产仅描述动作。GA_Aim 的 CanActivateAbility 检查持枪，Activate Ability → Wait Input Release → End Ability。GA_EquipWeapon 继续调用 Try Pickup Weapon。动画仍读取 IsAiming 与 HasEquippedWeapon，无需知道输入标签。

## 9. 配置清单

- DA_InputConfig 配置 IA_E-Pickup → InputTag.Interact、IA_Aim → InputTag.Aim。
- DA_AbilitySet 分别授予 GA_EquipWeapon 和 GA_Aim，填入相同标签。两者均设 OnInputTriggered。
- 检查标签拼写、空资产、重复绑定、能力实例策略、冷却、消耗、阻断和取消条件。没有新动画或特效依赖。

## 10. 验证与调试

未来实施后由作者在 BlasterMap 单机和双人监听服务器测试。按住 E 统计服务器请求次数，右键测试点按、长按、松开、取消和输入上下文切换。加延迟后测试拒绝和快速重按。断点依次检查输入标签、Spec 动态标签、InputPressed、激活句柄、预测键和任务回调。未实施，未运行。

## 11. 复盘与迁移

收益是新增与替换能力时少改角色代码。成本是增加两份配置、标签一致性检查和输入清理。先用实际需求决定是否拆组件。若只有两个固定能力，保留现有实现更省维护成本。

UE 5.7 源码可从 GameplayAbilitySpec.h、AbilitySystemComponent_Abilities.cpp、AbilityTask_WaitInputRelease.cpp 复习。Lyra 示例重点看 LyraInputComponent、LyraAbilitySystemComponent::ProcessAbilityInput 和 LyraGameplayAbility 的激活策略。

## 12. 可复用提示词

- 对照当前项目，将拾取和瞄准逐项迁移到输入标签，保留原有网络策略并列出可回退步骤。
- 新增一个按住才重试的能力，解释它与持续到松开的能力有何区别。
- 排查快速释放后能力残留，跟踪输入条目、预测键和任务释放事件。
