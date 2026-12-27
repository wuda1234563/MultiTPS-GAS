# GameplayTag 复制入门｜为什么其他玩家能看到我瞄准

> 记录场景：MultiTPS，UE 5.7，按住右键瞄准。先看第 1、2、4 节判断标签会不会同步，再按第 10 节实测。

## 1. 学习目标

**先问谁把标签加到了哪个对象上，再问这份状态通过什么机制发给谁。** 在编辑器里能选到 `State.Aiming`，只能说明项目认识这个名字。玩家 A 现在是否瞄准，要查询角色 A 的能力系统组件（Ability System Component，简称 ASC）。

每台机器都能认识“瞄准”这个词。只有服务器确认角色 A 正在瞄准，并把状态同步给观察者，观察者才能据此播放 A 的瞄准动画。

## 2. 需求与验收标准

假设 A 和 B 都在同一局且互相可见。只有 A 持枪按住右键。下表是服务器确认且复制到达后的预期。

| 在哪台机器观察 | 查询谁的 ASC | State.Aiming | 谁的镜头放大 |
|---|---|---|---|
| 服务器 | 角色 A | 有 | 专用服务器没有玩家镜头 |
| A 的客户端 | 自己的角色 A | 有 | A |
| B 的客户端 | 角色 A 的本地副本 | 有 | B 的镜头不变 |
| B 的客户端 | 自己的角色 B | 无 | B 的镜头不变 |

松开后，A 的标签应消失，B 看到 A 放下枪。B 从始至终都没有获得 A 的瞄准状态。B 只是能读取自己机器上那份角色 A 的状态。

## 3. 核心概念预习

- **注册**让引擎知道标签路径。项目中由 `TpsGameplayTags.cpp:5` 定义原生标签，C++ 名称为 `TpsGameplayTags::State_Aiming`。
- **持有**表示某个 ASC 上有这个标签。假设两个独立来源各授予一次，计数就可能从 0 变 1 再变 2。移除其中一个后仍然持有，降到 0 才失去。计数不等同于某个效果的堆叠层数。
- **复制**是服务器把允许同步的状态发给相应客户端。只有能接收这个角色和组件更新的连接才有机会收到。“所有相关客户端”不保证覆盖地图上每台机器。
- **预测**是操作者在服务器答复前先显示效果。自己看到镜头放大，不能单独证明服务器已同意，也不能证明别人已收到标签。

## 4. 类型与职责设计：哪些方式会同步

以下讨论服务器给可复制角色的 ASC 添加状态。除预测能力等有明确网络流程的情况外，在客户端直接添加标签只影响本地。

| 标签来源 | 其他客户端能看到吗 | 由谁负责移除 |
|---|---|---|
| 注册原生标签，或在项目设置中创建标签 | 仅定义名字，不会让任何角色自动持有 | 无运行时状态 |
| GameplayAbility 的 Activation Owned Tags | UE 5.7 默认开启复制，需核对 Replicate Activation Owned Tags，且服务器实际激活了能力 | GAS 在能力结束或取消时移除该来源 |
| 持续或无限期 GameplayEffect 的 Granted Tags | 服务器上的效果生效期间由 GAS 处理标签同步。观察者可以知道标签存在，即使没收到完整效果数据 | 效果失效、被抑制或移除时由 GAS 处理 |
| 普通 AddLooseGameplayTag(Tag) | 默认策略 None，只改调用端。Loose 指手动管理的标签 | 调用方配对移除 |
| 显式指定复制策略的 Loose Tag | 取决于策略和网络后端，见下表 | 调用方用相同策略配对移除 |
| 普通 FGameplayTag 或 FGameplayTagContainer 成员 | 普通成员不会自动同步。按 UE 属性复制规则声明并注册后可以同步该字段 | 业务代码维护字段 |

**容易混淆的三处**：GA 的 Asset Tags 标识能力自身；Activation Required Tags 是前置条件；Activation Owned Tags 才在激活期间授予角色。一个复制过来的普通标签字段也不会自动写入 ASC。瞬时效果没有持续生命周期，不适合维持按住瞄准状态。

### 标签存在性与计数

UE 5.7 的 `EGameplayTagReplicationState` 定义见 `GameplayEffectTypes.h:1051–1055`。下表按常规标签计数复制路径理解。

| 策略 | 拥有客户端 | 其他相关客户端 |
|---|---|---|
| None | 不通过该策略下发 | 不下发 |
| TagOnly | 有或无 | 有或无 |
| CountToOwner | 存在性及计数 | 有或无 |
| TagAndCountToAll | 存在性及计数 | 存在性及计数 |

`CountToOwner` 中的 Owner 限定的是精确计数。它和只把属性发给拥有者的 `COND_OwnerOnly` 不同。引擎枚举注释指出，使用 Iris 网络复制系统时 CountToOwner 与 TagAndCountToAll 行为相同。具体计数还要核对所用序列化路径。瞄准只需要查询有没有标签。

## 5. 分步实现流程

1. **确认复制基础。** `TpsCharacter.cpp:35–36` 开启 ASC 复制并使用 Mixed。Mixed 主要决定完整 GameplayEffect 数据的发送范围，不能用它推断所有 Loose Tag 都会复制。
2. **选择状态来源。** 瞄准持续到松键，适合由能力生命周期管理。把 `State.Aiming` 放进 GA_Aim 的 Activation Owned Tags。不要再手动加同一标签，否则可能多出一份计数。
3. **选择读取方式。** 动画通过 `TpsCharacter.cpp:128–131` 的 IsAiming 查询本机角色的 ASC。镜头由 OnAimTagChanged 响应，EndPlay 解除绑定。持枪转向由装备引用变化驱动，详见 UpdateWeaponRotationMode。
4. **只在本地控制的角色上改镜头。** `TpsCharacter.cpp:153、203` 检查本地控制权。动画更新要覆盖其他角色的本地副本。

### 如果将来需要手动同步一个状态

以下假设 Tag 已注册，ASC 有效，逻辑在服务器执行。两段调用分别放在状态开始和结束处。此例用于理解 API，不要叠加到 GA_Aim。

```cpp
// 开始时只添加一次
ASC->AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);

// 结束或取消时配对移除
ASC->RemoveLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly);
```

若状态随技能结束，优先让 GA 管理。若来自持续眩晕等有期限的效果，优先让 GameplayEffect 管理。手动方式要自行覆盖中断和清理路径。

## 6. GAS 运行时流程

按下右键 → ASC 按输入编号找到能力 → 客户端和服务器分别检查是否持枪 → 激活期间授予标签 → Wait Input Release → End Ability → 移除标签。这个例子没有额外消耗和冷却。

**没有复制动画蓝图的布尔变量，为什么动画仍能同步？** 每台机器都可以从角色副本的 ASC 读取同一份已同步状态，再给本地动画变量赋值。与复制 `bIsAiming` 的传统方案相比，这里由引擎内部的标签容器承载状态，仍然发生了网络复制。

## 7. 网络执行流程

```text
A 按右键
├─ A 预测激活，立即获得本地标签并开始缩放
└─ GAS 请求服务器激活，预测键关联这一次请求与结果
   ├─ 通过 → 服务器获得标签 → B 的角色 A 副本收到状态 → 更新动画
   └─ 拒绝 → A 的预测能力结束 → 移除预测标签 → 恢复表现
```

激活请求和释放事件走 GAS 的网络调用，标签复制负责传播持续状态。B 无需执行 A 的 GA。属性更新可能合并，极短的按下和松开可能只让 B 看到最终状态。晚加入者在获得角色及其当前状态后仍可显示持续瞄准。不能用标签变化次数统计子弹数等逐次事件。

### 查询、委托和 OnRep

- `HasMatchingGameplayTag` 回答“现在有吗”。它支持层级匹配，例如持有 State.Aiming 时查询父标签 State 也能匹配。
- `RegisterAndCallGameplayTagEvent` 默认监听 NewOrRemoved。注册时若计数已大于 0，会马上回调。随后 0 → 1 和 1 → 0 触发，1 → 2 和 2 → 1 不触发。需要每次计数变化可以选 AnyCountChange，但客户端只能观察到本机实际获知的变化。
- 标签委托能响应本地预测、服务器修改或复制带来的变化。它不是服务器确认通知，也不负责发包。C++ 的 OnRep 通常在属性复制到接收端时触发。

## 8. 蓝图连线概要

- GA_Aim 的 CanActivateAbility 从传入的 Actor Info 获取 Avatar Actor，转换为 TpsCharacter 后返回 Has Equipped Weapon。服务器必须独立判断。
- Event ActivateAbility → Wait Input Release（Test Already Released 开启）→ End Ability。
- ABP_TpsCharacter 从缓存角色读取 Is Aiming → 设置本地 bIsAiming → 混合 Hip 与 Ironsights。保留站立和蹲伏分支。

## 9. 配置清单与源码索引

GA_Aim 计划使用 Local Predicted、Instanced Per Actor、Client Or Server。核对项目中的 Replicate Activation Owned Tags。无需额外的瞄准状态 RPC、复制布尔值或 GameplayEffect。

UE 5.7 源码根目录为 `Engine/Plugins/Runtime/GameplayAbilities/Source/GameplayAbilities/`。

| 要验证的问题 | 文件及行号 |
|---|---|
| 激活标签默认开启复制吗 | Public/GameplayAbilitiesDeveloperSettings.h:76 |
| 能力何时添加和移除标签 | Private/Abilities/GameplayAbility.cpp:983、870 |
| 手动添加和移除默认用什么策略 | Public/AbilitySystemComponent.h:650、660 |
| 效果授予标签如何更新 | Private/GameplayEffect.cpp:4580、4875 |
| 标签容器在哪里注册网络复制 | Private/AbilitySystemComponent.cpp:1789–1790 |
| 发送时如何区分拥有者与旁观者计数 | Private/GameplayEffectTypes.cpp:598、654 |
| 注册委托时何时立即调用 | Private/AbilitySystemComponent.cpp:832 |

## 10. 验证与调试

**已核对 UE 5.7 源码及角色 C++。2026-12-24 作者反馈瞄准功能测试正常。以下为专项验证方法，未逐项确认各端标签计数、模拟延迟和拒绝路径。**

1. 配好 GA_Aim 后，在 BlasterMap、BP_TpsGameMode 下用双人监听服务器运行。让远端 A 拾枪，主机 B 观察。两端打开 `showdebug abilitysystem`，确认调试目标是同一角色 A，也可在动画调试器选中对应实例。
2. A 按住右键两秒。先看 A 的镜头，再看服务器上 A 的标签，最后看 B 画面中的 A。B 的镜头应保持原状。
3. 交换角色，由主机瞄准、远端观察。这一步能验证真正的模拟客户端是否收到了标签。若要同时观察独立的服务器、操作者和旁观者，使用专用服务器加两个客户端。
4. 松键、快速按放、加延迟后重试。检查最终状态，断点放在 StartAiming、OnAimTagChanged、StopAiming 和 IsAiming。仅操作者正常时先查服务器是否有标签，再查复制设置和观察端的调试对象。
5. 在测试环境临时让服务器拒绝远端的激活请求，观察 A 的预测是否撤回。空手按键会被本地预检查拦截，不能用来证明服务器拒绝路径正常。

## 11. 复盘与迁移

复习顺序：先读《GameplayTag 的三种管理方案与 MULTITPS_API》理解名字从哪来，再读本篇判断状态怎么同步，最后读《GAS 按住瞄准与本地预测实现笔记》完成接线。

判断题：B 能看到 A 瞄准，是否说明 B 自己的 ASC 也有 State.Aiming？答案是否。B 查询的是 A 的副本。当前武器是哪一把仍需要 EquippedWeapon 引用，标签只能回答状态问题。

## 12. 可复用提示词

用项目中的一个状态，分别说明标签由谁添加、哪台机器有权确认、复制给谁、何时移除、客户端如何恢复表现。给出一个能区分本地预测与服务器确认的多人测试。
