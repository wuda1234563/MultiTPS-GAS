#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TpsProjectileActor.generated.h"

class UBoxComponent;

UCLASS()
class MULTITPS_API ATpsProjectileActor : public AActor
{
	GENERATED_BODY()

public:
	ATpsProjectileActor();

private:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "投射物", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UBoxComponent> CollisionBox;
};
