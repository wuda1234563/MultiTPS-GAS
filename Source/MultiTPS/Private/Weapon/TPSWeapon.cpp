#include "Weapon/TPSWeapon.h"

#include "Animation/AnimMontage.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/Character.h"
#include "Net/UnrealNetwork.h"
#include "PlayerController/TpsPlayerController.h"

ATPSWeapon::ATPSWeapon()
{
	bReplicates = true;
	SetReplicateMovement(false);

	WeaponMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("WeaponMesh"));
	SetRootComponent(WeaponMesh);
	WeaponMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WeaponMesh->SetSimulatePhysics(false);
	WeaponMesh->SetGenerateOverlapEvents(false);

	AreaSphere = CreateDefaultSubobject<USphereComponent>(TEXT("AreaSphere"));
	AreaSphere->SetupAttachment(WeaponMesh);
	AreaSphere->InitSphereRadius(150.0f);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AreaSphere->SetCollisionObjectType(ECC_WorldDynamic);
	AreaSphere->SetCollisionResponseToAllChannels(ECR_Ignore);
	AreaSphere->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	AreaSphere->SetGenerateOverlapEvents(false);

	PickupWidget = CreateDefaultSubobject<UWidgetComponent>(TEXT("PickupWidget"));
	PickupWidget->SetupAttachment(WeaponMesh);
	PickupWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PickupWidget->SetGenerateOverlapEvents(false);
	PickupWidget->SetVisibility(false);
}

void ATPSWeapon::BeginPlay()
{
	Super::BeginPlay();

	// 服务器和单机执行拾取范围检测。
	if (!IsNetMode(NM_Client))
	{
		WeaponState = EWeaponState::EWS_Initial;
		AreaSphere->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::OnAreaSphereBeginOverlap);
		AreaSphere->OnComponentEndOverlap.AddDynamic(this, &ThisClass::OnAreaSphereEndOverlap);
		AreaSphere->SetGenerateOverlapEvents(true);
		AreaSphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);

		// 关卡开局时，初始重叠可能只更新缓存，尚未广播事件。
		UpdateOverlappingPlayers(true);
	}
}

void ATPSWeapon::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (!IsNetMode(NM_Client))
	{
		AreaSphere->OnComponentBeginOverlap.RemoveDynamic(this, &ThisClass::OnAreaSphereBeginOverlap);
		AreaSphere->OnComponentEndOverlap.RemoveDynamic(this, &ThisClass::OnAreaSphereEndOverlap);
		UpdateOverlappingPlayers(false);
	}

	Super::EndPlay(EndPlayReason);
}

void ATPSWeapon::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATPSWeapon, WeaponState);
}

bool ATPSWeapon::IsCharacterInPickupArea(const ACharacter& Character) const
{
	return WeaponState == EWeaponState::EWS_Initial &&
		AreaSphere->IsOverlappingComponent(Character.GetCapsuleComponent());
}

bool ATPSWeapon::TryEquip(ACharacter& Character, FName SocketName)
{
	if (!HasAuthority() || !IsCharacterInPickupArea(Character))
	{
		return false;
	}

	USkeletalMeshComponent* Mesh = Character.GetMesh();
	if (!Mesh || !Mesh->DoesSocketExist(SocketName) ||
		!AttachToComponent(Mesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName))
	{
		return false;
	}

	WeaponState = EWeaponState::EWS_Equipped;
	SetOwner(&Character);
	// 关闭检测前清理所有仍在范围内的玩家，包括同时抢枪的其他玩家。
	UpdateOverlappingPlayers(false);
	AreaSphere->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	AreaSphere->SetGenerateOverlapEvents(false);
	return true;
}

UAnimMontage* ATPSWeapon::GetFireMontage(bool bAiming) const
{
	return bAiming ? FireAimMontage.Get() : FireHipMontage.Get();
}

void ATPSWeapon::SetPickupWidgetVisible(bool bVisible)
{
	PickupWidget->SetVisibility(bVisible);
}

void ATPSWeapon::OnAreaSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UpdatePickupRange(OtherActor, OtherComponent, true);
}

void ATPSWeapon::OnAreaSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex)
{
	UpdatePickupRange(OtherActor, OtherComponent, false);
}

void ATPSWeapon::UpdatePickupRange(AActor* OtherActor, UPrimitiveComponent* OtherComponent, bool bInRange)
{
	ACharacter* Character = Cast<ACharacter>(OtherActor);
	if (!Character || OtherComponent != Character->GetCapsuleComponent())
	{
		return;
	}

	if (ATpsPlayerController* PlayerController = Cast<ATpsPlayerController>(Character->GetController()))
	{
		PlayerController->SetWeaponInPickupRange(this, bInRange);
	}
}

void ATPSWeapon::UpdateOverlappingPlayers(bool bInRange)
{
	TArray<UPrimitiveComponent*> OverlappingComponents;
	AreaSphere->GetOverlappingComponents(OverlappingComponents);
	for (UPrimitiveComponent* Component : OverlappingComponents)
	{
		UpdatePickupRange(Component->GetOwner(), Component, bInRange);
	}
}
