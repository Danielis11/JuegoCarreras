#include "Carrera/SafetyCar.h"

#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASafetyCar::ASafetyCar()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Malla(TEXT("/Game/Vehicles/SportsCar/SKM_SportsCar.SKM_SportsCar"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cubo(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatLuz(TEXT("/Game/JuegoCarreras/Materiales/M_LuzEmisiva.M_LuzEmisiva"));
	MaterialLuz = MatLuz.Object;

	Carroceria = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Carroceria"));
	RootComponent = Carroceria;
	Carroceria->SetSkeletalMesh(Malla.Object);
	Carroceria->SetCollisionEnabled(ECollisionEnabled::NoCollision);   // nadie puede chocar con el
	Carroceria->SetCastShadow(true);

	// barra de luces del techo: dos mitades que destellan alternadas
	for (int32 k = 0; k < 2; ++k)
	{
		UStaticMeshComponent* B = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Barra%d"), k));
		B->SetupAttachment(Carroceria);
		B->SetStaticMesh(Cubo.Object);
		B->SetRelativeLocation(FVector(-15.f, k == 0 ? -28.f : 28.f, 132.f));
		B->SetRelativeScale3D(FVector(0.14f, 0.5f, 0.07f));
		B->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		B->SetCastShadow(false);
		Barra.Add(B);
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("Destello%d"), k));
		L->SetupAttachment(B);
		L->SetLightColor(FLinearColor(1.f, 0.55f, 0.05f));
		L->SetAttenuationRadius(900.f);
		L->SetCastShadows(false);
		L->SetIntensity(0.f);
		Destellos.Add(L);
	}
}

void ASafetyCar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (MatsBarra.Num() == 0 && MaterialLuz)
	{
		for (UStaticMeshComponent* B : Barra)
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialLuz, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.5f, 0.02f));
			B->SetMaterial(0, M);
			MatsBarra.Add(M);
		}
	}
	const float T = GetWorld()->GetTimeSeconds();
	for (int32 k = 0; k < Barra.Num(); ++k)
	{
		// destellos dobles alternando lado
		const float Fase = FMath::Fmod(T * 1.6f + k * 0.5f, 1.f);
		const bool bOn = bLuces && (Fase < 0.12f || (Fase > 0.22f && Fase < 0.34f));
		if (MatsBarra.IsValidIndex(k))
		{
			MatsBarra[k]->SetScalarParameterValue(TEXT("Brillo"), bOn ? 120.f : 2.f);
		}
		Destellos[k]->SetIntensity(bOn ? 9000.f : 0.f);
	}
}
