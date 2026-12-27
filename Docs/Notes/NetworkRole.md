# Network Role、LocalRole 与 RemoteRole 学习笔记

记录日期：2026-10-28\
适用版本：UE 5.7\
范围：正常联网、已完成控制与初始复制的玩家 Character。本文是概念笔记和实验指南，不包含玩法代码或资产修改。

## 1. 学习目标

- 理解同一个 Character 在服务器、拥有客户端和其他客户端上的网络职责。
- 能预测 PIE 各窗口中 `GetLocalRole()` 与 `GetRemoteRole()` 的显示结果。
- 区分权威身份、本地控制、网络模式和网络所有权，避免写错执行条件。
- 将这些判断用于后续移动、射击、伤害和 GAS 技能学习。

## 2. 场景假设与验收标准

本文主要采用监听服务器场景：服务器既运行游戏规则，也供主机玩家游玩。

| 标记 | 所在位置 | 含义 |
|---|---|---|
| H | 监听服务器／主机窗口 | 主机玩家及其 Character |
| A | 客户端 A 窗口 | 远程玩家 A 及其 Character |
| B | 客户端 B 窗口 | 远程玩家 B 及其 Character |

三个 Character 都由服务器生成，开启复制，分别由对应的 PlayerController 控制，并且对各窗口都具有网络相关性，即服务器需要把它们同步给这些客户端。

验收目标：能够解释下面九个 Character 实例的角色组合，尤其是主机自己的 Character，以及客户端观察其他玩家时的结果。初始生成、尚未控制、断开连接、回放或自定义网络实现不直接套用此表。

## 3. 核心概念：先理解谁决定结果

### 3.1 同一个角色，在不同世界中有不同实例

玩家 A 的 Character 在服务器、客户端 A 和客户端 B 中各有一个实例。这些实例代表同一个网络角色，但不是跨机器共享的同一个 C++ 对象。

Network Role 描述的是某个 Actor 实例在网络中的职责，不是给玩家永久贴上的身份标签。

以玩家 A 向前移动为例：

1. 客户端 A 接收本地输入，可以先预测移动，让操作及时反馈。
2. 客户端 A 向服务器发送移动相关数据；标准 CharacterMovement 有自己的移动通信与校验机制。
3. 服务器执行权威移动逻辑，必要时纠正客户端 A。
4. 服务器将相应移动状态同步给其他相关客户端。
5. 客户端 B 根据同步结果模拟、平滑显示 A 的移动。

这里的“预测”是客户端先算出暂时结果，之后接受服务器确认或纠正。它不意味着客户端有权决定伤害、资源消耗和胜负。

### 3.2 ENetRole 的四个常用值

| 枚举 | 中文含义 | 在普通联网 Character 中的典型职责 |
|---|---|---|
| `ROLE_Authority` | 权威角色 | 服务器上的实例，负责权威游戏状态 |
| `ROLE_AutonomousProxy` | 自主代理 | 拥有客户端上的自身角色，处理本地输入并参与移动预测 |
| `ROLE_SimulatedProxy` | 模拟代理 | 客户端上的其他角色，依据服务器状态模拟和显示 |
| `ROLE_None` | 无网络角色 | 对应方向没有网络角色，例如不复制的本地 Actor，其 RemoteRole 通常为 None |

这些是典型职责。仅有某个 Role 值不会自动为任意 Actor 实现输入、预测、平滑或安全校验；这些能力还依赖相应组件和系统。

### 3.3 LocalRole 与 RemoteRole

- `GetLocalRole()`：当前这个 Actor 实例在本地是什么角色。通常所说的 Role 指它。
- `GetRemoteRole()`：用于描述该 Actor 远端网络角色的字段。服务器上的这个单一字段不能完整表达它在每一个客户端上的不同身份。

“远端”是同一个网络 Actor 在另一端的表示，不是场景中距离自己很远的另一个玩家。

## 4. 关键类型与职责边界

| 类型／系统 | 与本笔记有关的职责 |
|---|---|
| `AActor` | 提供 LocalRole、RemoteRole、复制和网络所有权等基础机制 |
| `APawn` / `ACharacter` | 表示可被控制的角色，提供 `IsLocallyControlled()` 等查询 |
| `APlayerController` | 代表玩家的控制关系；服务器有各玩家的 Controller，客户端通常只有自己的 PlayerController |
| `UCharacterMovementComponent` | 提供标准 Character 的联网移动、预测与纠正能力 |
| 角色蓝图／调试显示 | 在各窗口中显示当前实例的查询结果 |

本笔记不需要新增 C++ 类型、接口、组件或数据资产。蓝图显示只读取状态，不修改 Role，也不向服务器发送调试请求。

网络所有权表示 Actor 通过 Owner 链归属于哪个网络连接；它会影响远程调用和条件复制。玩家拥有某个 Actor，并不代表该客户端拥有这个 Actor 的权威，也不代表所有拥有的 Actor 都会成为 AutonomousProxy。

## 5. 监听服务器 PIE 的完整对照

### 5.1 LocalRole

| 观察窗口 | 主机角色 H | 客户端角色 A | 客户端角色 B |
|---|---|---|---|
| 服务器／主机窗口 | Authority | Authority | Authority |
| 客户端 A 窗口 | SimulatedProxy | AutonomousProxy | SimulatedProxy |
| 客户端 B 窗口 | SimulatedProxy | SimulatedProxy | AutonomousProxy |

服务器上的所有这些 Character 都是 Authority，包括由远程玩家控制的角色。输入来自哪里，与服务器实例是否拥有权威，是两个问题。

主机玩家直接控制服务器世界里的 H，因此 H 在主机窗口中也是 Authority。主机不会为了自己的正常游戏视图再拥有一个单独的 AutonomousProxy Character。

### 5.2 RemoteRole

| 观察窗口 | 主机角色 H | 客户端角色 A | 客户端角色 B |
|---|---|---|---|
| 服务器／主机窗口 | SimulatedProxy | AutonomousProxy | AutonomousProxy |
| 客户端 A 窗口 | Authority | Authority | Authority |
| 客户端 B 窗口 | Authority | Authority | Authority |

客户端上的这些 Character，其远端权威实例都在服务器，因此 RemoteRole 均为 Authority。

### 5.3 合并速查表

下表每格均为 **LocalRole / RemoteRole**。

| 观察窗口 | 主机角色 H | 客户端角色 A | 客户端角色 B |
|---|---|---|---|
| 服务器／主机 | Authority / SimulatedProxy | Authority / AutonomousProxy | Authority / AutonomousProxy |
| 客户端 A | SimulatedProxy / Authority | AutonomousProxy / Authority | SimulatedProxy / Authority |
| 客户端 B | SimulatedProxy / Authority | SimulatedProxy / Authority | AutonomousProxy / Authority |

## 6. RemoteRole 最容易误解的地方

问题：服务器上 A Character 的 RemoteRole 是 AutonomousProxy，为什么客户端 B 看到 A 的 LocalRole 却是 SimulatedProxy？

服务器上的 RemoteRole 不是一张“所有客户端的身份列表”。复制系统还会判断当前接收连接是否拥有这个 Actor：

| A Character 发往哪里 | 接收端 A Character 的 LocalRole |
|---|---|
| 拥有它的客户端 A | AutonomousProxy |
| 不拥有它的客户端 B | SimulatedProxy |

在 UE 5.7 的传统 ActorChannel 复制路径中，`FScopedRoleDowngrade` 会在向非拥有连接复制时，临时把 AutonomousProxy 按 SimulatedProxy 处理，之后恢复服务器字段。

所以不能推断“服务器 RemoteRole 是 AutonomousProxy，所有客户端的 LocalRole 就都是 AutonomousProxy”。把两端角色理解为互换有助于入门，但必须带上“具体是哪条连接”的前提。

## 7. 网络判断 API 与其他 PIE 模式

### 7.1 应该根据什么问题选择 API

| 想判断的问题 | 常用 API | 注意事项 |
|---|---|---|
| 当前 Actor 实例是否拥有权威？ | `HasAuthority()` | 判断 Actor 身份，不直接等同于判断服务器世界 |
| 当前 Pawn 是否由本机控制器控制？ | `IsLocallyControlled()` | 能覆盖监听服务器的主机玩家 |
| 当前实例的具体 Role 是什么？ | `GetLocalRole()` | 本地控制与 Authority 可以同时成立 |
| 当前世界是什么网络模式？ | `GetNetMode()` | 区分 Standalone、Client、ListenServer、DedicatedServer |
| Actor 的远端角色字段是什么？ | `GetRemoteRole()` | 服务器字段不能直接当作每个客户端的实际身份 |

| 观察位置与角色 | `HasAuthority()` | `IsLocallyControlled()` |
|---|---|---|
| 主机窗口：H | true | true |
| 主机窗口：A | true | false |
| 客户端 A：A | false | true |
| 客户端 A：B | false | false |

客户端自行生成、没有参与服务器复制的本地 Actor，也可能拥有 Authority。这不赋予它修改服务器状态的权限，因此不要用 `HasAuthority()` 代替“当前世界是否为服务器”的判断。

### 7.2 专用服务器

专用服务器只运行服务器逻辑，没有本地玩家。假设各 Character 已由对应远程玩家控制：

- 服务器上的玩家 Character：Authority / AutonomousProxy。
- 客户端上自己的 Character：AutonomousProxy / Authority。
- 客户端上其他玩家的 Character：SimulatedProxy / Authority。

PIE 的 Play As Client 通常会使用另起的服务器。应结合实际 PIE 设置和 NetMode 确认拓扑，不能只根据窗口编号判断。

### 7.3 单机 Standalone

没有联网时，LocalRole 通常为 Authority。RemoteRole 仍可能反映类的复制默认配置，例如 Character 可能显示 SimulatedProxy，不能据此认定已经存在远端连接。

## 8. 蓝图观察步骤

建议在已有 Character 蓝图的调试显示中读取以下信息：

```text
当前窗口的网络模式
角色实例名或玩家标识
Get Local Role
Get Remote Role
Is Locally Controlled
```

连线概要：

```text
手动调试事件／已有调试刷新入口
    → 从当前 Character 的 Self 读取上述状态
    → 将枚举转换为文本
    → Format Text
    → 更新角色头顶的 Text Render 或已有调试界面
```

每个世界都应读取自己的 Character 实例。不要只在服务器生成文字后将文字复制给所有客户端，否则客户端显示的会是服务器视角的结果。

调试显示不需要 Server RPC、Client RPC 或 NetMulticast。RPC 是跨网络调用函数的机制，这里只需本地读取。不要为了静态观察给正式玩法新增持续 Tick；可以在角色稳定后手动刷新。

## 9. 实验配置清单

- [ ] 使用已有 Character 及其蓝图，不创建新的 Unreal C++ 类。
- [ ] Character 开启复制，并由正确的 PlayerController 控制。
- [ ] PIE 选择 Play As Listen Server，玩家数设为 3。
- [ ] 让三个角色处于能互相观察、具有网络相关性的范围内。
- [ ] 调试显示能区分当前窗口和当前角色。
- [ ] 完成初始控制与复制后，再读取并记录结果。
- [ ] 验证专用服务器时，记录实际服务器数量、客户端数量和 NetMode。

本笔记不要求配置 GameplayTag、Attribute、GameplayEffect、GameplayAbility、GameplayCue、AbilityTask、Montage、音效、特效或 DataAsset，也不修改网络更新频率。

## 10. 验证、源码依据与常见错误

### 10.1 PIE 验证步骤

1. 启动监听服务器和两个客户端，确认 H、A、B 的归属。
2. 在主机窗口读取三个 Character：LocalRole 都应为 Authority，RemoteRole 依次为 SimulatedProxy、AutonomousProxy、AutonomousProxy。
3. 在客户端 A 读取三个 Character：只有 A 的 LocalRole 为 AutonomousProxy，其余为 SimulatedProxy；三者 RemoteRole 均为 Authority。
4. 在客户端 B 做相同检查，只有 B 的 LocalRole 为 AutonomousProxy。
5. 对照 `IsLocallyControlled()`：主机窗口的 H、客户端 A 的 A、客户端 B 的 B 为 true。
6. 按需切换至专用服务器或单机模式，对照第 7 节。

| 验证项目 | 当前状态 |
|---|---|
| UE 5.7 源码核对 | 已完成，依据如下 |
| Markdown 内容与文件一致性检查 | 本次记录时检查 |
| 监听服务器 + 两个客户端 PIE | 待实际运行验证 |
| 专用服务器与 Standalone | 待实际运行验证 |
| 高延迟、丢包、控制权切换 | 未验证；本笔记没有新增相关运行逻辑 |

### 10.2 UE 5.7 源码阅读入口

以下均为相对于引擎目录的路径，避免笔记依赖某台机器的安装位置：

- `Engine/Source/Runtime/Engine/Private/Pawn.cpp`：`APawn::PossessedBy()`，非单机环境下为远程玩家控制的 Pawn 设置自主代理；本地主机控制器不走该分支。
- 同文件：`APawn::IsLocallyControlled()`，通过 Controller 查询是否本地控制。
- `Engine/Source/Runtime/Engine/Private/Actor.cpp`：`AActor::SetAutonomousProxy()`，设置 AutonomousProxy 或 SimulatedProxy 对应的 RemoteRole。
- 同文件：`AActor::ExchangeNetRoles()`，阅读角色交换相关逻辑。
- `Engine/Source/Runtime/Engine/Private/DataChannel.cpp`：`FScopedRoleDowngrade`，向非拥有连接复制时临时按模拟代理处理。

以上是本机 UE 5.7 源码核对结果。复制后端或引擎版本不同，内部实现入口可能变化，应以实际使用版本为准。

### 10.3 常见错误

| 现象／错误认识 | 排查方向 |
|---|---|
| “服务器上的远程玩家应该是 AutonomousProxy” | 先确认读的是 LocalRole 还是 RemoteRole；服务器 LocalRole 应为 Authority |
| “只有 AutonomousProxy 才是我控制的角色” | 主机自身为 Authority；本地控制应查询 `IsLocallyControlled()` |
| “客户端上的 Authority 说明客户端成为了服务器” | 检查是否为客户端自己生成的本地 Actor，并查看 NetMode |
| “服务器 RemoteRole 为 AutonomousProxy，其他客户端也必须一样” | 检查拥有连接与非拥有连接的区别 |
| 客户端自己的 Character 暂时显示 SimulatedProxy | 检查控制关系、初始复制是否完成，以及是否读取了正确实例 |
| 所有窗口都显示服务器结果 | 检查调试文本是否由服务器生成后复制，或读取了错误世界 |
| Print String 的输出混在一起 | 单进程 PIE 的屏幕消息可能串窗；加入世界／角色标识，或使用各角色独立显示 |

## 11. 复盘与迁移

每次分析联网逻辑，固定按以下顺序思考：

1. 确认当前世界的 NetMode。
2. 确认正在观察哪个 Actor 的哪个本地实例。
3. 确认谁控制它、它归属哪个网络连接。
4. 查询 LocalRole，再结合具体连接理解 RemoteRole。
5. 将逻辑分成服务器确认的结果、本地输入与预测、其他客户端表现。
6. 用服务器、拥有客户端和其他客户端三个视角验证。

迁移到 GAS 时，Role 只能帮助理解执行位置，不能单独决定 Ability 的预测行为。还需结合 Ability 的网络执行策略、ASC 的 OwnerActor 与 AvatarActor、网络所有权和预测机制分析。本文不实现 GAS 授予、激活、消耗、冷却或取消流程。

角色切换、死亡重生、断线和网络延迟可能改变观察时机与控制关系。实际玩法仍应由服务器验证客户端请求，防止非法参数、重复伤害或重复消耗；显示出正确 Role 本身不能证明这些安全与同步逻辑正确。

## 12. 可复用提示词

**复习概念：**

> 以监听服务器主机 H、客户端 A、客户端 B 为例，解释同一个 Character 在三个世界中的 LocalRole 和 RemoteRole。列出对照表，重点解释主机为什么是 Authority，以及服务器 RemoteRole 为 AutonomousProxy 时其他客户端为什么看到 SimulatedProxy。

**设计观察实验：**

> 使用已有 Character 蓝图设计一个只读取状态的 PIE 实验，显示 LocalRole、RemoteRole、IsLocallyControlled 和网络模式。说明监听服务器与专用服务器的预期结果，并区分已验证项与待验证项。

**排查不符合预期的结果：**

> 我观察到的网络角色与预期不同。请先检查 PIE 拓扑、当前世界、Actor 生成位置、复制设置、控制关系、网络所有权和读取时机，再解释原因；不要先通过手动修改 Role 来掩盖问题。
