#include "Vehiculos/CocheDeportivo.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/ConstructorHelpers.h"

ACocheDeportivo::ACocheDeportivo()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Malla(TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar.SKM_SportsCar"));
	if (Malla.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(Malla.Object);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> Anim(TEXT("/Game/Vehicles/SportsCar/SportsCar_AnimBP"));
	if (Anim.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(Anim.Class);
	}
}
