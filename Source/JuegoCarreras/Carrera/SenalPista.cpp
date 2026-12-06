#include "Carrera/SenalPista.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float SenalAltoPoste = 180.f;   // cm hasta la base del panel
	constexpr float SenalAltoPanel = 110.f;
}

ASenalPista::ASenalPista()
{
	PrimaryActorTick.bCanEverTick = false;

	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cubo(TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto CrearCubo = [this](const TCHAR* Nombre)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Nombre);
		C->SetupAttachment(Raiz);
		if (Cubo.Succeeded())
		{
			C->SetStaticMesh(Cubo.Object);
		}
		// sin colision: es decorado y un choque a 250 km/h contra un poste invisible seria injusto
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	// el cubo basico mide 100 cm
	Poste = CrearCubo(TEXT("Poste"));
	Poste->SetRelativeScale3D(FVector(0.12f, 0.12f, SenalAltoPoste / 100.f));
	Poste->SetRelativeLocation(FVector(0.f, 0.f, SenalAltoPoste * 0.5f));

	Panel = CrearCubo(TEXT("Panel"));

	Texto = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Texto"));
	Texto->SetupAttachment(Raiz);
	Texto->SetHorizontalAlignment(EHTA_Center);
	Texto->SetVerticalAlignment(EVRTA_TextCenter);
	Texto->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// el texto se lee desde -X (los coches que llegan)
	Texto->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Mat(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	MaterialBase = Mat.Succeeded() ? Mat.Object : nullptr;

	Texto->SetText(FText::FromString(TEXT("100")));
	ColocarPiezas(140.f);
}

void ASenalPista::ColocarPiezas(float Ancho)
{
	Panel->SetRelativeScale3D(FVector(0.08f, Ancho / 100.f, SenalAltoPanel / 100.f));
	Panel->SetRelativeLocation(FVector(0.f, 0.f, SenalAltoPoste + SenalAltoPanel * 0.5f));
	Texto->SetWorldSize(SenalAltoPanel * 0.8f);
	Texto->SetRelativeLocation(FVector(-6.f, 0.f, SenalAltoPoste + SenalAltoPanel * 0.5f));
}

void ASenalPista::Configurar(const FString& InTexto, FLinearColor ColorPanel, FLinearColor ColorTexto, float Ancho)
{
	ColocarPiezas(Ancho);
	Texto->SetText(FText::FromString(InTexto));
	Texto->SetTextRenderColor(ColorTexto.ToFColor(true));
	if (MaterialBase)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialBase, this);
		M->SetVectorParameterValue(TEXT("Color"), ColorPanel);
		Panel->SetMaterial(0, M);
		UMaterialInstanceDynamic* MP = UMaterialInstanceDynamic::Create(MaterialBase, this);
		MP->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.08f, 0.08f, 0.08f));
		Poste->SetMaterial(0, MP);
	}
}

void ASenalPista::PegarAlSuelo()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const FVector P = GetActorLocation();
	TArray<FHitResult> Hits;
	FCollisionObjectQueryParams Objetos;
	Objetos.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Q(TEXT("SenalPista"), false, this);
	W->LineTraceMultiByObjectType(Hits, P + FVector(0.f, 0.f, 800.f), P - FVector(0.f, 0.f, 3000.f), Objetos, Q);
	for (const FHitResult& Hit : Hits)
	{
		// se ignoran los muros invisibles (p. ej. los Collidior del Drift Track)
		if (Hit.GetActor() && !Hit.GetActor()->IsHidden())
		{
			SetActorLocation(Hit.ImpactPoint);
			return;
		}
	}
}
