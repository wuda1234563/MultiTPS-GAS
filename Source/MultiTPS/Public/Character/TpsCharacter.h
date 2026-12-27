// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "TpsCharacter.generated.h"

class ATPSWeapon;
class UAnimMontage;
class UCameraComponent;
class UGameplayAbility;
class UInputAction;
class USkeletalMeshComponent;
class USpringArmComponent;
class UTpsAbilitySystemComponent;
struct FInputActionValue;

UCLASS()
class MULTITPS_API ATpsCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	// Sets default values for this character's properties
	ATpsCharacter();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** 由服务器上的拾取能力调用，目标由服务器选择。 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Weapon")
	bool TryPickupWeapon();

	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool HasEquippedWeapon() const;

	/** 供开火能力在本地预测和服务器激活检查中查询。 */
	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	bool CanFireCurrentWeapon() const;

	/** 开火能力通过角色查询本次动作和表现标签。 */
	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	UAnimMontage* GetCurrentFireMontage() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	FGameplayTag GetCurrentFireCueTag() const;

	/** 仅供表现层定位当前武器，未装备时返回空。 */
	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	USkeletalMeshComponent* GetCurrentWeaponMesh() const;

	UFUNCTION(BlueprintPure, Category = "Weapon|Fire")
	FName GetCurrentMuzzleSocketName() const;

	/** 供本地和模拟角色的动画实例查询瞄准状态。 */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	bool IsAiming() const;

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PossessedBy(AController* NewController) override;
	virtual void UnPossessed() override;
	virtual void OnRep_Controller() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Third-person camera boom that controls camera distance and rotation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USpringArmComponent> CameraBoom;

	/** Third-person follow camera attached to the camera boom. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camera", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UCameraComponent> FollowCamera;

	/** Enhanced Input action used for camera-relative movement. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UInputAction> MoveAction;

	/** 左右旋转使用的 Enhanced Input 动作。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UInputAction> TurnAction;

	/** 上下旋转使用的 Enhanced Input 动作。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UInputAction> LookAction;

	/** 跳跃使用的 Enhanced Input 动作。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UInputAction> JumpAction;

	/** 按住蹲伏，松开或取消输入时请求起身。 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<const UInputAction> CrouchAction;

	/** Moves the character relative to the controller's horizontal facing direction. */
	void Move(const FInputActionValue& Value);
	void Turn(const FInputActionValue& Value);
	void LookUp(const FInputActionValue& Value);
	void StartCrouching();
	void StopCrouching();

public:
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

private:
	void InitializeAbilitySystem();
	void ActivateInteractAbility();
	void StartAiming();
	void StopAiming();
	void OnAimTagChanged(FGameplayTag Tag, int32 NewCount);
	void StartFire();
	void StopFire();
	void RequestFireShot();
	void OnAbilityCommitted(UGameplayAbility* Ability);
	void ResetWeaponInputOnControlLoss();

	FDelegateHandle AimTagChangedHandle;
	FDelegateHandle FireCommitHandle;
	FTimerHandle FireTimer;
	TWeakObjectPtr<ATPSWeapon> HeldFireWeapon;
	double NextFireTime = 0.0;
	float DefaultFieldOfView = 0.0f;
	TOptional<float> TargetFieldOfView;

	/** 按住瞄准，松开或取消输入时退出。 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<const UInputAction> AimAction;

	/** 由服务器授予、拥有客户端预测激活的持续瞄准能力。 */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TSubclassOf<UGameplayAbility> AimAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<const UInputAction> FireAction;

	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TSubclassOf<UGameplayAbility> FireAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim", meta = (ClampMin = "5.0", ClampMax = "170.0"))
	float AimFieldOfView = 65.0f;

	UPROPERTY(EditDefaultsOnly, Category = "Camera|Aim", meta = (ClampMin = "0.1"))
	float AimInterpSpeed = 15.0f;

	UPROPERTY(VisibleAnywhere, Category = "Abilities")
	TObjectPtr<UTpsAbilitySystemComponent> AbilitySystemComponent;

	/** 交互输入动作，在角色蓝图中配置。 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TObjectPtr<const UInputAction> InteractAction;

	/** 服务器授予、交互按键请求激活的能力。 */
	UPROPERTY(EditDefaultsOnly, Category = "Abilities")
	TSubclassOf<UGameplayAbility> InteractAbility;

	UPROPERTY(EditDefaultsOnly, Category = "Weapon")
	FName WeaponSocketName = TEXT("RightHandSocket");

	void UpdateWeaponRotationMode();

	UFUNCTION()
	void OnRep_EquippedWeapon();

	/** 服务器确认装备后同步给相关客户端，驱动转向和持枪姿势。 */
	UPROPERTY(ReplicatedUsing = OnRep_EquippedWeapon, Transient)
	TObjectPtr<ATPSWeapon> EquippedWeapon;
};
