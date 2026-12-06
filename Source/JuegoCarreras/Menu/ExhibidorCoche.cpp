#include "Menu/ExhibidorCoche.h"
#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AExhibidorCoche::AExhibidorCoche()
{
	PrimaryActorTick.bCanEverTick = true;

	Raiz = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
	RootComponent = Raiz;

	Giratorio = CreateDefaultSubobject<USceneComponent>(TEXT("Giratorio"));
	Giratorio->SetupAttachment(Raiz);

	Plataforma = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plataforma"));
	Plataforma->SetupAttachment(Giratorio);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cilindro(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cilindro.Succeeded())
	{
		Plataforma->SetStaticMesh(Cilindro.Object);
	}
	// Cilindro basico: 100 cm de diametro y alto, centrado -> disco de 7 m x 20 cm con la cara superior en z = 0
	Plataforma->SetRelativeScale3D(FVector(7.f, 7.f, 0.2f));
	Plataforma->SetRelativeLocation(FVector(0.f, 0.f, -10.f));

	// Estilo garaje nocturno: aro de neon cian bajo la plataforma y dos luces de contorno de color
	Anillo = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Anillo"));
	Anillo->SetupAttachment(Raiz);
	if (Cilindro.Succeeded())
	{
		Anillo->SetStaticMesh(Cilindro.Object);
	}
	Anillo->SetRelativeScale3D(FVector(7.25f, 7.25f, 0.08f));
	Anillo->SetRelativeLocation(FVector(0.f, 0.f, -16.f));
	Anillo->SetCastShadow(false);
	Anillo->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	auto CrearLuz = [this](const TCHAR* Nombre, const FVector& Pos, const FLinearColor& Color)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Nombre);
		L->SetupAttachment(Raiz);
		L->SetRelativeLocation(Pos);
		L->SetIntensityUnits(ELightUnits::Candelas);
		L->SetIntensity(900.f);
		L->SetAttenuationRadius(1400.f);
		L->SetLightColor(Color);
		L->SetCastShadows(false);
		return L;
	};
	LuzCian = CrearLuz(TEXT("LuzCian"), FVector(-420.f, -380.f, 160.f), FLinearColor(0.f, 0.7f, 1.f));
	LuzNaranja = CrearLuz(TEXT("LuzNaranja"), FVector(-420.f, 380.f, 160.f), FLinearColor(1.f, 0.35f, 0.05f));

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatLuz(TEXT("/Game/JuegoCarreras/Materiales/M_LuzEmisiva.M_LuzEmisiva"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatBase(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	MaterialLuz = MatLuz.Object;
	MaterialBase = MatBase.Object;
}

void AExhibidorCoche::BeginPlay()
{
	Super::BeginPlay();
	if (MaterialBase)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialBase, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.025f, 0.028f, 0.035f));
		Plataforma->SetMaterial(0, M);
	}
	if (MaterialLuz)
	{
		MatAnillo = UMaterialInstanceDynamic::Create(MaterialLuz, this);
		MatAnillo->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.f, 0.7f, 1.f));
		MatAnillo->SetScalarParameterValue(TEXT("Brillo"), 8.f);
		Anillo->SetMaterial(0, MatAnillo);
	}
}

void AExhibidorCoche::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Giratorio->AddLocalRotation(FRotator(0.f, VelocidadGiro * DeltaSeconds, 0.f));
	// el aro "respira" despacio
	Tiempo += DeltaSeconds;
	if (MatAnillo)
	{
		MatAnillo->SetScalarParameterValue(TEXT("Brillo"), 6.f + 3.f * FMath::Sin(Tiempo * 1.6f));
	}
}

void AExhibidorCoche::MostrarCoche(const FInfoCoche& Info)
{
	if (CocheMostrado)
	{
		CocheMostrado->Destroy();
		CocheMostrado = nullptr;
	}
	if (!Info.Clase || !GetWorld())
	{
		return;
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	CocheMostrado = GetWorld()->SpawnActor<ACarreraVehiculo>(Info.Clase, Giratorio->GetComponentTransform(), Params);
	if (!CocheMostrado)
	{
		return;
	}

	CocheMostrado->PrepararParaExhibicion();
	CocheMostrado->SetActorTransform(Giratorio->GetComponentTransform());
	CocheMostrado->AttachToComponent(Giratorio, FAttachmentTransformRules::KeepWorldTransform);
	if (UMaterialInterface* Pintura = Info.Pintura.LoadSynchronous())
	{
		CocheMostrado->AplicarPintura(Pintura);
	}
}
