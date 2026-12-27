// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/TpsCharacter.h"

#include "Abilities/GameplayAbility.h"
#include "Camera/CameraComponent.h"
#include "EnhancedInputComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameplayAbilitySpec.h"
#include "InputActionValue.h"
#include "GameplayTags/TpsGameplayTags.h"
#include "Net/UnrealNetwork.h"
#include "PlayerController/TpsPlayerController.h"
#include "TimerManager.h"
#include "TpsASC/TpsAbilitySystemComponent.h"
#include "Weapon/TPSWeapon.h"

namespace TpsAim
{
	constexpr int32 InputID = 1;
}

namespace TpsFire
{
	constexpr int32 InputID = 2;
}

// Sets default values
ATpsCharacter::ATpsCharacter()
{
	// Set this character to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;
	UpdateWeaponRotationMode();
	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;

	AbilitySystemComponent = CreateDefaultSubobject<UTpsAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 300.0f;
	CameraBoom->bUsePawnControlRotation = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

}

// Called when the game starts or when spawned
void ATpsCharacter::BeginPlay()
{
	DefaultFieldOfView = FollowCamera->FieldOfView;
	FireCommitHandle = AbilitySystemComponent->AbilityCommittedCallbacks.AddUObject(this, &ThisClass::OnAbilityCommitted);
	AimTagChangedHandle = AbilitySystemComponent->RegisterAndCallGameplayTagEvent(
		TpsGameplayTags::State_Aiming, FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(this, &ThisClass::OnAimTagChanged));
	InitializeAbilitySystem();
	Super::BeginPlay();
}

void ATpsCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(FireTimer);
	AbilitySystemComponent->AbilityCommittedCallbacks.Remove(FireCommitHandle);
	AbilitySystemComponent->UnregisterGameplayTagEvent(AimTagChangedHandle, TpsGameplayTags::State_Aiming);
	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* ATpsCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void ATpsCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitializeAbilitySystem();
}

void ATpsCharacter::UnPossessed()
{
	ResetWeaponInputOnControlLoss();
	Super::UnPossessed();
	AbilitySystemComponent->RefreshAbilityActorInfo();
}

void ATpsCharacter::OnRep_Controller()
{
	Super::OnRep_Controller();
	if (!GetController())
	{
		ResetWeaponInputOnControlLoss();
	}
	InitializeAbilitySystem();
}

void ATpsCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ATpsCharacter, EquippedWeapon);
}

void ATpsCharacter::InitializeAbilitySystem()
{
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	// 同一个角色可能多次初始化，服务器只授予一份交互能力。
	if (HasAuthority() && InteractAbility && !AbilitySystemComponent->FindAbilitySpecFromClass(InteractAbility))
	{
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(InteractAbility));
	}

	if (HasAuthority() && AimAbility && !AbilitySystemComponent->FindAbilitySpecFromClass(AimAbility))
	{
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AimAbility, 1, TpsAim::InputID));
	}

	if (HasAuthority() && FireAbility && !AbilitySystemComponent->FindAbilitySpecFromClass(FireAbility))
	{
		AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(FireAbility, 1, TpsFire::InputID));
	}
}

void ATpsCharacter::ActivateInteractAbility()
{
	if (InteractAbility)
	{
		AbilitySystemComponent->TryActivateAbilityByClass(InteractAbility, /*bAllowRemoteActivation=*/true);
	}
}

bool ATpsCharacter::HasEquippedWeapon() const
{
	return IsValid(EquippedWeapon);
}

UAnimMontage* ATpsCharacter::GetCurrentFireMontage() const
{
	return HasEquippedWeapon() ? EquippedWeapon->GetFireMontage(IsAiming()) : nullptr;
}

FGameplayTag ATpsCharacter::GetCurrentFireCueTag() const
{
	return HasEquippedWeapon() ? EquippedWeapon->GetFireCueTag() : FGameplayTag();
}

USkeletalMeshComponent* ATpsCharacter::GetCurrentWeaponMesh() const
{
	return HasEquippedWeapon() ? EquippedWeapon->GetWeaponMesh() : nullptr;
}

FName ATpsCharacter::GetCurrentMuzzleSocketName() const
{
	return HasEquippedWeapon() ? EquippedWeapon->GetMuzzleSocketName() : NAME_None;
}

bool ATpsCharacter::CanFireCurrentWeapon() const
{
	if (!GetController() || !HasEquippedWeapon())
	{
		return false;
	}

	// 仅服务器接收远端请求时容忍少量到达抖动，提前量会计入下一发。
	const double Tolerance = HasAuthority() && !IsLocallyControlled()
		? FMath::Min(0.02, EquippedWeapon->GetFireInterval() * 0.2) : 0.0;
	return GetWorld()->GetTimeSeconds() + Tolerance + UE_SMALL_NUMBER >= NextFireTime;
}

void ATpsCharacter::OnAbilityCommitted(UGameplayAbility* Ability)
{
	if (!Ability || Ability->GetClass() != FireAbility.Get() || !HasEquippedWeapon())
	{
		return;
	}

	// 每端只在提交成功后推进自己的射击时钟。最多补偿一帧，卡顿后不积攒连发次数。
	const double Now = GetWorld()->GetTimeSeconds();
	const double Interval = EquippedWeapon->GetFireInterval();
	const double LateAllowance = FMath::Min<double>(GetWorld()->GetDeltaSeconds(), Interval * 0.25);
	const bool bResumeAfterPause = NextFireTime <= 0.0 || Now - NextFireTime > LateAllowance + UE_SMALL_NUMBER;
	NextFireTime = (bResumeAfterPause ? Now : NextFireTime) + Interval;
}

void ATpsCharacter::StartFire()
{
	if (!IsLocallyControlled() || !HasEquippedWeapon() || !FireAbility || HeldFireWeapon.IsValid())
	{
		return;
	}

	HeldFireWeapon = EquippedWeapon.Get();
	RequestFireShot();
}

void ATpsCharacter::RequestFireShot()
{
	if (!IsLocallyControlled() || !HeldFireWeapon.IsValid() || HeldFireWeapon.Get() != EquippedWeapon.Get())
	{
		StopFire();
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (CanFireCurrentWeapon())
	{
		AbilitySystemComponent->AbilityLocalInputPressed(TpsFire::InputID);
	}

	if (HeldFireWeapon.IsValid() && HeldFireWeapon.Get() == EquippedWeapon.Get() && EquippedWeapon->IsAutomatic())
	{
		// 阻断或提交失败时按武器间隔重试，禁止同一帧补发。
		const float Delay = NextFireTime > Now + UE_SMALL_NUMBER
			? static_cast<float>(NextFireTime - Now) : EquippedWeapon->GetFireInterval();
		GetWorldTimerManager().SetTimer(FireTimer, this, &ThisClass::RequestFireShot, Delay, false);
	}
}

void ATpsCharacter::StopFire()
{
	GetWorldTimerManager().ClearTimer(FireTimer);
	HeldFireWeapon.Reset();
	AbilitySystemComponent->AbilityLocalInputReleased(TpsFire::InputID);
}

bool ATpsCharacter::IsAiming() const
{
	return AbilitySystemComponent->HasMatchingGameplayTag(TpsGameplayTags::State_Aiming);
}

void ATpsCharacter::StartAiming()
{
	if (HasEquippedWeapon())
	{
		AbilitySystemComponent->AbilityLocalInputPressed(TpsAim::InputID);
	}
}

void ATpsCharacter::StopAiming()
{
	// 即使武器已失效，也要通知等待松键的能力结束。
	AbilitySystemComponent->AbilityLocalInputReleased(TpsAim::InputID);
}

void ATpsCharacter::UpdateWeaponRotationMode()
{
	const bool bEquipped = HasEquippedWeapon();
	bUseControllerRotationYaw = bEquipped;
	GetCharacterMovement()->bOrientRotationToMovement = !bEquipped;
}

void ATpsCharacter::OnRep_EquippedWeapon()
{
	if (HeldFireWeapon.IsValid() && HeldFireWeapon.Get() != EquippedWeapon.Get())
	{
		StopFire();
	}
	UpdateWeaponRotationMode();
}

void ATpsCharacter::OnAimTagChanged(FGameplayTag Tag, int32 NewCount)
{
	if (IsLocallyControlled())
	{
		TargetFieldOfView = NewCount > 0 ? AimFieldOfView : DefaultFieldOfView;
	}
}

void ATpsCharacter::ResetWeaponInputOnControlLoss()
{
	GetWorldTimerManager().ClearTimer(FireTimer);
	HeldFireWeapon.Reset();
	for (const int32 InputID : { TpsAim::InputID, TpsFire::InputID })
	{
		FGameplayAbilitySpec* Spec = AbilitySystemComponent->FindAbilitySpecFromInputID(InputID);
		if (!Spec)
		{
			continue;
		}

		Spec->InputPressed = false;
		if (UGameplayAbility* Instance = Spec->GetPrimaryInstance(); Instance && Instance->IsActive())
		{
			// 失去所有权的客户端只清理本地预测，服务器负责通知取消。
			Instance->CancelAbility(Spec->Handle, Instance->GetCurrentActorInfo(),
				Instance->GetCurrentActivationInfoRef(), HasAuthority());
		}
	}

	TargetFieldOfView.Reset();
	if (HasActorBegunPlay())
	{
		FollowCamera->SetFieldOfView(DefaultFieldOfView);
	}
}

bool ATpsCharacter::TryPickupWeapon()
{
	if (!HasAuthority() || HasEquippedWeapon())
	{
		return false;
	}

	ATpsPlayerController* PC = Cast<ATpsPlayerController>(GetController());
	ATPSWeapon* Weapon = PC ? PC->FindNearestPickupWeapon() : nullptr;
	if (!Weapon || !Weapon->TryEquip(*this, WeaponSocketName))
	{
		return false;
	}

	EquippedWeapon = Weapon;
	UpdateWeaponRotationMode();
	PC->ClearPickupRange();
	return true;
}

// Called every frame
void ATpsCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (TargetFieldOfView.IsSet() && IsLocallyControlled())
	{
		const float Target = TargetFieldOfView.GetValue();
		const float Current = FMath::FInterpTo(FollowCamera->FieldOfView, Target, DeltaTime, AimInterpSpeed);
		if (FMath::IsNearlyEqual(Current, Target, 0.01f))
		{
			TargetFieldOfView.Reset();
			FollowCamera->SetFieldOfView(Target);
		}
		else
		{
			FollowCamera->SetFieldOfView(Current);
		}
	}
}

// Called to bind functionality to input
void ATpsCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		if (MoveAction)
		{
			EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ThisClass::Move);
		}

		if (TurnAction)
		{
			EnhancedInputComponent->BindAction(TurnAction, ETriggerEvent::Triggered, this, &ThisClass::Turn);
		}

		if (LookAction)
		{
			EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ThisClass::LookUp);
		}

		if (InteractAction)
		{
			EnhancedInputComponent->BindAction(InteractAction, ETriggerEvent::Started, this, &ThisClass::ActivateInteractAbility);
		}

		if (AimAction)
		{
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Started, this, &ThisClass::StartAiming);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Completed, this, &ThisClass::StopAiming);
			EnhancedInputComponent->BindAction(AimAction, ETriggerEvent::Canceled, this, &ThisClass::StopAiming);
		}

		if (FireAction)
		{
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Started, this, &ThisClass::StartFire);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Completed, this, &ThisClass::StopFire);
			EnhancedInputComponent->BindAction(FireAction, ETriggerEvent::Canceled, this, &ThisClass::StopFire);
		}

		if (CrouchAction)
		{
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Started, this, &ThisClass::StartCrouching);
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Completed, this, &ThisClass::StopCrouching);
			EnhancedInputComponent->BindAction(CrouchAction, ETriggerEvent::Canceled, this, &ThisClass::StopCrouching);
		}

		if (JumpAction)
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		}
	}
}

void ATpsCharacter::StartCrouching()
{
	Crouch();
}

void ATpsCharacter::StopCrouching()
{
	UnCrouch();
}

void ATpsCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D MovementVector = Value.Get<FVector2D>();
	const FRotator ControlRotation = Controller ? Controller->GetControlRotation() : FRotator::ZeroRotator;
	const FRotator YawRotation(0.0f, ControlRotation.Yaw, 0.0f);

	const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);
	const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

	AddMovementInput(ForwardDirection, MovementVector.Y);
	AddMovementInput(RightDirection, MovementVector.X);
}

void ATpsCharacter::Turn(const FInputActionValue& Value)
{
	AddControllerYawInput(Value.Get<float>());
}

void ATpsCharacter::LookUp(const FInputActionValue& Value)
{
	AddControllerPitchInput(Value.Get<float>());
}
