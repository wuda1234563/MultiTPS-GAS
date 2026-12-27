// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "TpsPlayerController.generated.h"

class ATPSWeapon;
class UInputMappingContext;

/**
 *
 */
UCLASS()
class MULTITPS_API ATpsPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	void SetWeaponInPickupRange(ATPSWeapon* Weapon, bool bInRange);
	ATPSWeapon* FindNearestPickupWeapon() const;
	void ClearPickupRange();

protected:
	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;


	/** Mapping context added to the local player's Enhanced Input subsystem. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	TObjectPtr<const UInputMappingContext> DefaultMappingContext;

private:
	UFUNCTION()
	void OnRep_WeaponsInPickupRange(const TArray<ATPSWeapon*>& PreviousWeapons);

	UPROPERTY(ReplicatedUsing = OnRep_WeaponsInPickupRange)
	TArray<TObjectPtr<ATPSWeapon>> WeaponsInPickupRange;
};
