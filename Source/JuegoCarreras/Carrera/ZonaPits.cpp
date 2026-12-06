#include "Carrera/ZonaPits.h"
#include "Vehiculos/CocheF1.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AZonaPits::AZonaPits()
{
	PrimaryActorTick.bCanEverTick = false;

	Zona = CreateDefaultSubobject<UBoxComponent>(TEXT("Zona"));
	Zona->SetBoxExtent(FVector(700.f, 500.f, 300.f));
	Zona->SetCollisionProfileName(UCollisionProfile::CustomCollisionProfileName);
	Zona->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Zona->SetCollisionResponseToAllChannels(ECR_Ignore);
	Zona->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Overlap);
	Zona->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Overlap);
	Zona->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Zona->SetGenerateOverlapEvents(true);
	Zona->ShapeColor = FColor::Yellow;
	RootComponent = Zona;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plano(TEXT("/Engine/BasicShapes/Plane.Plane"));
	Pintura = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pintura"));
	Pintura->SetupAttachment(Zona);
	if (Plano.Succeeded())
	{
		Pintura->SetStaticMesh(Plano.Object);
	}
	Pintura->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pintura->SetCastShadow(false);

	auto CrearLetrero = [this](const TCHAR* Nombre, const TCHAR* Texto, float Tam)
	{
		UTextRenderComponent* T = CreateDefaultSubobject<UTextRenderComponent>(Nombre);
		T->SetupAttachment(Zona);
		T->SetText(FText::FromString(Texto));
		T->SetTextRenderColor(FColor(255, 210, 20));
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetWorldSize(Tam);
		T->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return T;
	};
	// Letrero de pie, mirando a los coches que llegan
	Letrero = CrearLetrero(TEXT("Letrero"), TEXT("PIT BOX"), 260.f);
	Letrero->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	// Letras pintadas en el suelo
	LetreroSuelo = CrearLetrero(TEXT("LetreroSuelo"), TEXT("BOX"), 420.f);
	LetreroSuelo->SetTextRenderColor(FColor(20, 20, 20));
	LetreroSuelo->SetRelativeRotation(FRotator(90.f, 180.f, 0.f));

	Zona->OnComponentBeginOverlap.AddDynamic(this, &AZonaPits::AlEntrar);
	Zona->OnComponentEndOverlap.AddDynamic(this, &AZonaPits::AlSalir);

	SetTamano(1400.f, 1000.f);
}

void AZonaPits::SetTamano(float Largo, float Ancho)
{
	Zona->SetBoxExtent(FVector(Largo * 0.5f, Ancho * 0.5f, 300.f));
	// el plano basico mide 100 x 100
	Pintura->SetRelativeScale3D(FVector(Largo / 100.f, Ancho / 100.f, 1.f));
	Letrero->SetRelativeLocation(FVector(-Largo * 0.5f, Ancho * 0.5f + 150.f, 50.f));
}

void AZonaPits::BeginPlay()
{
	Super::BeginPlay();
	PegarAlSuelo();
	// el aviso "PIT BOX" sale en el HUD (con la distancia); el letrero flotante solo se ve en el editor
	Letrero->SetHiddenInGame(true);

	if (UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(Base, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.72f, 0.02f));
		Pintura->SetMaterial(0, M);
	}
}

void AZonaPits::PegarAlSuelo()
{
	UWorld* W = GetWorld();
	if (!W)
	{
		return;
	}
	const FVector Centro = GetActorLocation();
	FHitResult Hit;
	FCollisionQueryParams P(TEXT("ZonaPits"), false, this);
	FCollisionObjectQueryParams Objetos;
	Objetos.AddObjectTypesToQuery(ECC_WorldStatic);
	if (W->LineTraceSingleByObjectType(Hit, Centro + FVector(0.f, 0.f, 600.f), Centro - FVector(0.f, 0.f, 3000.f), Objetos, P))
	{
		// la zona queda centrada 1,5 m sobre el asfalto y la pintura justo encima del suelo
		SetActorLocation(FVector(Centro.X, Centro.Y, Hit.ImpactPoint.Z + 150.f));
		Pintura->SetRelativeLocation(FVector(0.f, 0.f, -147.f));
		LetreroSuelo->SetRelativeLocation(FVector(0.f, 0.f, -145.f));
		FVector L = Letrero->GetRelativeLocation();
		L.Z = 170.f;
		Letrero->SetRelativeLocation(L);
	}
}

void AZonaPits::AlEntrar(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp,
	int32 IndiceCuerpo, bool bBarrido, const FHitResult& Hit)
{
	if (ACocheF1* F1 = Cast<ACocheF1>(Otro))
	{
		F1->SetEnZonaBoxes(true);
	}
}

void AZonaPits::AlSalir(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp, int32 IndiceCuerpo)
{
	if (ACocheF1* F1 = Cast<ACocheF1>(Otro))
	{
		F1->SetEnZonaBoxes(false);
	}
}
