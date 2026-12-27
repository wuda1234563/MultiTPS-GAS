// Fill out your copyright notice in the Description page of Project Settings.


#include "PlayerController/TpsPlayerController.h"

#include "Character/TpsCharacter.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Character.h"
#include "InputMappingContext.h"
#include "Net/UnrealNetwork.h"
#include "Weapon/TPSWeapon.h"

void ATpsPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController() || !DefaultMappingContext)
	{
		return;
	}

	if (ULocalPlayer* LocalPlayer = GetLocalPlayer())
	{
		if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem =
			LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
		{
			InputSubsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
}

void ATpsPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);

	ACharacter* ControlledCharacter = GetCharacter();
	if (!ControlledCharacter || ControlledCharacter != InPawn)
	{
		return;
	}

	// 角色可能在被控制前就已经进入拾取范围。
	TArray<AActor*> OverlappingWeapons;
	ControlledCharacter->GetCapsuleComponent()->GetOverlappingActors(OverlappingWeapons, ATPSWeapon::StaticClass());
	for (AActor* Actor : OverlappingWeapons)
	{
		ATPSWeapon* Weapon = CastChecked<ATPSWeapon>(Actor);
		if (Weapon->IsCharacterInPickupArea(*ControlledCharacter))
		{
			SetWeaponInPickupRange(Weapon, true);
		}
	}
}

void ATpsPlayerController::OnUnPossess()
{
	ClearPickupRange();
	Super::OnUnPossess();
}

void ATpsPlayerController::ClearPickupRange()
{
	TArray<ATPSWeapon*> PreviousWeapons = ObjectPtrDecay(WeaponsInPickupRange);
	WeaponsInPickupRange.Reset();
	OnRep_WeaponsInPickupRange(PreviousWeapons);
}

ATPSWeapon* ATpsPlayerController::FindNearestPickupWeapon() const
{
	const ACharacter* ControlledCharacter = GetCharacter();
	if (!HasAuthority() || !ControlledCharacter)
	{
		return nullptr;
	}

	ATPSWeapon* Nearest = nullptr;
	double BestDistanceSq = TNumericLimits<double>::Max();
	for (ATPSWeapon* Weapon : WeaponsInPickupRange)
	{
		if (IsValid(Weapon) && Weapon->IsCharacterInPickupArea(*ControlledCharacter))
		{
			const double DistanceSq = ControlledCharacter->GetSquaredDistanceTo(Weapon);
			if (DistanceSq < BestDistanceSq)
			{
				Nearest = Weapon;
				BestDistanceSq = DistanceSq;
			}
		}
	}
	return Nearest;
}

void ATpsPlayerController::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ATpsPlayerController, WeaponsInPickupRange, COND_OwnerOnly);
}

void ATpsPlayerController::SetWeaponInPickupRange(ATPSWeapon* Weapon, bool bInRange)
{
	if (!HasAuthority() || WeaponsInPickupRange.Contains(Weapon) == bInRange)
	{
		return;
	}

	// 监听主机和单机直接应用变化，远端玩家通过属性复制收到结果。
	if (bInRange)
	{
		const ATpsCharacter* ControlledCharacter = Cast<ATpsCharacter>(GetCharacter());
		if (ControlledCharacter && ControlledCharacter->HasEquippedWeapon())
		{
			return;
		}
		WeaponsInPickupRange.Add(Weapon);
	}
	else
	{
		WeaponsInPickupRange.Remove(Weapon);
	}

	if (GetLocalPlayer() && IsValid(Weapon))
	{
		Weapon->SetPickupWidgetVisible(bInRange);
	}
}

void ATpsPlayerController::OnRep_WeaponsInPickupRange(const TArray<ATPSWeapon*>& PreviousWeapons)
{
	if (!GetLocalPlayer())
	{
		return;
	}

	for (ATPSWeapon* Weapon : PreviousWeapons)
	{
		if (IsValid(Weapon) && !WeaponsInPickupRange.Contains(Weapon))
		{
			Weapon->SetPickupWidgetVisible(false);
		}
	}

	for (ATPSWeapon* Weapon : WeaponsInPickupRange)
	{
		if (IsValid(Weapon) && !PreviousWeapons.Contains(Weapon))
		{
			Weapon->SetPickupWidgetVisible(true);
		}
	}
}
