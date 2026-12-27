# TPSWeapon 基础组件

## 功能与组件

`ATPSWeapon` 提供关卡武器的骨骼模型、服务器端拾取范围检测和玩家本地的拾取提示。C++ 创建组件并设置网络与碰撞默认值。子蓝图用于选择 Skeletal Mesh、调整拾取球半径和相对位置。

| 组件 | 默认设置 |
| --- | --- |
| `WeaponMesh` | 根组件。关闭碰撞、物理模拟和重叠事件。 |
| `AreaSphere` | 挂到 `WeaponMesh`，半径为 150 cm。对象类型为 `WorldDynamic`，对 `Pawn` 响应 `Overlap`，其他通道响应 `Ignore`。 |
| `PickupWidget` | 挂到 `WeaponMesh`，关闭碰撞和重叠事件。默认隐藏。玩家角色进入拾取范围时，在该玩家本地显示。 |

`WeaponState` 是蓝图只读值，类型为 `EWeaponState`，包含 `EWS_Initial`、`EWS_Equipped`、`EWS_Dropped` 和 `EWS_Max`。新实例默认是 `EWS_Max`。服务器在 BeginPlay 设为 EWS_Initial，挂接成功后设为 EWS_Equipped 并关闭拾取球。状态复制给相关客户端。

## 网络行为

`AreaSphere` 构造时关闭碰撞和重叠事件。单机、监听服务器和专用服务器在 `BeginPlay()` 中先开启重叠事件，再切换为 `QueryOnly`。远端客户端保留构造时的禁用配置。服务器用自己的角色位置计算重叠，主机角色与远端玩家的角色都遵循同一套规则。

开启 Actor 复制用于同步服务器生成的武器，移动复制保持关闭。各端使用相同的蓝图资产。球体设置、重叠事件和 `WeaponState` 均由各端本地初始化，服务器持有有意义的重叠结果。服务器在启用球体前绑定 `OnComponentBeginOverlap` 和 `OnComponentEndOverlap`。事件只处理玩家控制角色的胶囊。服务器把进出结果写入该玩家控制器的武器列表，并仅同步给该玩家。远端客户端收到列表变化后更新本地组件可见性，监听主机和单机直接应用结果。进入两个范围会显示两把武器的提示，两名玩家进入同一范围时，各自的提示独立变化。

武器开局启用碰撞和玩家接管角色时，都检查已有重叠。武器离开关卡或角色失去控制时移除相关提示。按 E 拾取的配置见 [武器拾取 GA](Notes/GASWeaponPickup.md)。

## 子蓝图配置

1. 以 `ATPSWeapon` 为父类创建武器子蓝图，例如 `BP_TPSWeapon_Rifle`。
2. 在 `WeaponMesh` 的 Skeletal Mesh 属性中选择 `/Game/Assets/Weapons/NewFolder/Assault_Rifle_A`。若模型需要位置偏移，先确认武器根组件与美术资产的枢轴位置。
3. 在 `AreaSphere` 上根据武器尺寸微调 `Sphere Radius` 和相对位置，沿用 C++ 的碰撞默认值。
4. 将子蓝图放进关卡，或在服务器生成。检查使用的角色胶囊对象类型为 `Pawn`，开启 `Generate Overlap Events`，对 `WorldDynamic` 的响应为 `Overlap` 或 `Block`。
5. 每新增一个变体，检查网格是否正确、拾取球是否覆盖目标范围以及 `Replicates` 是否保持开启。同时核对 `PickupWidget` 的 Widget Class，以及关卡 GameMode 的 Player Controller Class 是否为 `BP_TpsPlayerController` 或其他 `ATpsPlayerController` 子类。

在武器子蓝图的组件树选择 `PickupWidget`，将 `Widget Class` 设为 `WBP_PickupWeapon`，再按模型高度调整相对位置。组件初始保持隐藏，可按界面需求在蓝图选择 Widget Space。

## 验证与调试

拾取提示接入后，原工程的 UE 5.7 `MultiTPSEditor Win64 Development` 完整构建通过。当前提示按各端一个本地玩家配置。

拾取提示待作者在编辑器中完成运行验收。打开 `BlasterMap`，使用 `BP_TpsGameMode`，放置两把已配置 `WBP_PickupWeapon` 的武器，让拾取范围部分交叠。

- 单机 PIE 中，从范围外走进再离开。应先隐藏、进入后显示、离开后隐藏。走到两个范围的交叠处应同时显示两把武器的提示。把其中一把武器放到角色出生点附近，验证开局站在球内时也会显示。
- 双玩家监听服务器 PIE 中，分别让主机和远端玩家走进同一把武器的范围。只有各自进入时才显示，各自离开时才隐藏。
- 提示未出现时，先检查 Widget Class、角色胶囊的重叠配置和 Player Controller Class。可在服务器的 `ATPSWeapon::OnAreaSphereBeginOverlap`、`OnAreaSphereEndOverlap` 以及远端客户端的 `ATpsPlayerController::OnRep_WeaponsInPickupRange` 设断点。主机可在 `ATpsPlayerController::SetWeaponInPickupRange` 检查可见性更新。

- 单机和双玩家监听服务器 PIE 中，用角色进出拾取球。服务器或单机应检测到范围变化，客户端应看到武器，且 `AreaSphere` 保持 `NoCollision`。服务器可观察 `OnComponentBeginOverlap` 和 `OnComponentEndOverlap`。
- 验证开局或运行时生成武器时已有角色处于球内，以及角色、相机和 `Visibility` 射线穿过武器时的行为。意外缺少重叠时，检查两边组件的事件开关、对象类型与碰撞响应。需要排查开局没有重叠广播时，可在 `UpdateOverlappingPlayers` 检查初始重叠。
- 基础版本的 UE 5.7 `MultiTPSEditor Win64 Development` 编译通过。临时蓝图编译通过，并验证了 `Assault_Rifle_A` 网格、半径覆盖和 `WeaponState` 默认值。
- 枚举成员增加 `EWS_` 前缀后，UnrealHeaderTool 和 C++ 编译通过。当前 MultiTPSEditor Win64 Development 编译链接通过。作者待验证运行时状态和挂接。
- 使用临时自动化验证通过单机和双玩家监听服务器 PIE。覆盖范围进出、运行时生成时角色已经在球内、服务端生成的武器复制到客户端、客户端球体禁用、角色扫掠及 `Camera` 和 `Visibility` 射线。
- 自动化使用本地 IP，运行时通过启动参数禁用 `MultiplayerSessions` 插件以隔离编辑器会话冲突。Steam 会话、视觉效果和流送关卡场景尚未验证。

相关笔记见 [TPSWeapon 实现笔记](Notes/TPSWeapon.md)。拾取范围与装备确认流程见[武器拾取说明](Notes/GASWeaponPickup.md)。

## 步枪单发与自动射击

ATpsProjectileWeapon 复用 ATPSWeapon 的两套角色蒙太奇、FireCueTag 与枪口挂点。GC_WeaponFire_Rifle 播放 Fire_Rifle_W，由动画通知触发枪口粒子与枪声。ATpsProjectileActor 只含关闭碰撞的 CollisionBox，暂不生成。 见 [开火配置和多人验收](Notes/GASFire.md)。C++ 编译通过。2026-12-27 作者确认客户端与服务器均可见单发开火特效。

BP_ProjectileWeapon 的 Automatic 默认关闭，步枪开启后按 Fire Rate RPM 调度，每发间隔为 60 / RPM。拥有客户端逐发预测，服务器通过 [GA_Fire 激活条件](Notes/GASFire.md#8-蓝图连线概要) 检查射速。单次能力启动蒙太奇后立即结束。自动射击已通过 Editor 编译，作者确认方案一已完成。多人射速、延迟与断控专项未逐项反馈。
