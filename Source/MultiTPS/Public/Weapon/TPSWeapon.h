#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "TPSWeapon.generated.h"

class ACharacter;
class UAnimMontage;
class UPrimitiveComponent;
class USkeletalMeshComponent;
class USphereComponent;
class UWidgetComponent;

UENUM(BlueprintType)
enum class EWeaponState : uint8
{
	EWS_Initial,
	EWS_Equipped,
	EWS_Dropped,
	EWS_Max
};

UCLASS()
class MULTITPS_API ATPSWeapon : public AActor
{
	GENERATED_BODY()

public:
	ATPSWeapon();

	bool IsCharacterInPickupArea(const ACharacter& Character) const;
	bool TryEquip(ACharacter& Character, FName SocketName);
	void SetPickupWidgetVisible(bool bVisible);

	UAnimMontage* GetFireMontage(bool bAiming) const;
	bool IsAutomatic() const { return bAutomatic; }
	float GetFireInterval() const { return 60.f / FMath::Max(1.f, FireRateRPM); }
	FGameplayTag GetFireCueTag() const { return FireCueTag; }
	USkeletalMeshComponent* GetWeaponMesh() const { return WeaponMesh.Get(); }
	FName GetMuzzleSocketName() const { return MuzzleSocketName; }

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UFUNCTION()
	void OnAreaSphereBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnAreaSphereEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex);

	void UpdatePickupRange(AActor* OtherActor, UPrimitiveComponent* OtherComponent, bool bInRange);
	void UpdateOverlappingPlayers(bool bInRange);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "武器", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USkeletalMeshComponent> WeaponMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "武器", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USphereComponent> AreaSphere;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "武器", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UWidgetComponent> PickupWidget;

	/** 服务器在开始游戏时初始化地面武器。 */
	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "武器", meta = (AllowPrivateAccess = "true"))
	EWeaponState WeaponState = EWeaponState::EWS_Max;

	/** 按住开火键时持续请求单发，默认保留半自动行为。 */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire")
	bool bAutomatic = false;

	/** 每分钟发射次数，半自动和全自动共用此限制。 */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire", meta = (ClampMin = "1.0", DisplayName = "Fire Rate RPM"))
	float FireRateRPM = 600.f;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire")
	TObjectPtr<UAnimMontage> FireHipMontage;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire")
	TObjectPtr<UAnimMontage> FireAimMontage;

	/** 由武器选择表现类型，具体资源由对应的 GameplayCue 配置。 */
	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire", meta = (Categories = "GameplayCue.Weapon.Fire"))
	FGameplayTag FireCueTag;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon|Fire")
	FName MuzzleSocketName = TEXT("MuzzleFlash");
};
