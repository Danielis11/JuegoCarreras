#include "Menu/ExhibidorCoche.h"
#include "Vehiculos/CocheF1.h"
#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SpotLightComponent.h"
#include "Components/PostProcessComponent.h"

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
	CrearEstudio();
}

void AExhibidorCoche::CrearEstudio()
{
	// Estudio oscuro alrededor del coche: pared curva detras (hacia +X, donde mira la camara), tiras de luz
	// horizontales del color del equipo, barras verticales blancas y dos focos cenitales suaves.
	static UStaticMesh* Cubo = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!Cubo || !MaterialBase)
	{
		return;
	}
	UMaterialInstanceDynamic* MatPared = UMaterialInstanceDynamic::Create(MaterialBase, this);
	MatPared->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.006f, 0.007f, 0.009f));
	if (MaterialLuz)
	{
		MatTiras = UMaterialInstanceDynamic::Create(MaterialLuz, this);
		MatTiras->SetVectorParameterValue(TEXT("Color"), ColorActual);
		MatTiras->SetScalarParameterValue(TEXT("Brillo"), 10.f);
		MatBlanco = UMaterialInstanceDynamic::Create(MaterialLuz, this);
		MatBlanco->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.95f, 1.f));
		MatBlanco->SetScalarParameterValue(TEXT("Brillo"), 6.f);
	}
	auto Pieza = [this](const FVector& Pos, const FRotator& Rot, const FVector& Escala, UMaterialInterface* Mat)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		C->SetStaticMesh(Cubo);
		C->SetupAttachment(Raiz);
		C->SetRelativeLocationAndRotation(Pos, Rot);
		C->SetRelativeScale3D(Escala);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		if (Mat) { C->SetMaterial(0, Mat); }
		C->RegisterComponent();
		return C;
	};
	const float Radio = 1500.f;
	const int32 Tramos = 22;
	for (int32 i = 0; i < Tramos; ++i)
	{
		const float Ang = FMath::DegreesToRadians(-100.f + 200.f * (i + 0.5f) / Tramos);
		const FVector Dir(FMath::Cos(Ang), FMath::Sin(Ang), 0.f);
		const FRotator Rot = Dir.Rotation();
		const float Ancho = 2.f * PI * Radio * (200.f / 360.f) / Tramos / 100.f + 0.1f;
		Pieza(Dir * Radio + FVector(0, 0, 700.f), Rot, FVector(0.3f, Ancho, 16.f), MatPared);
		if (MatTiras)
		{
			// dos tiras horizontales del color del equipo y una barra vertical blanca cada pocos tramos
			Pieza(Dir * (Radio - 20.f) + FVector(0, 0, 55.f), Rot, FVector(0.05f, Ancho, 0.06f), MatTiras);
			Pieza(Dir * (Radio - 20.f) + FVector(0, 0, 420.f), Rot, FVector(0.05f, Ancho, 0.03f), MatTiras);
			if (i % 3 == 1)
			{
				Pieza(Dir * (Radio - 22.f) + FVector(0, 0, 640.f), Rot, FVector(0.05f, 0.08f, 11.f), MatBlanco);
			}
		}
	}
	// suelo oscuro y brillante bajo todo el estudio (tapa el suelo claro del mapa)
	{
		static UStaticMesh* Cil = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInstanceDynamic* MatSuelo = UMaterialInstanceDynamic::Create(MaterialBase, this);
		MatSuelo->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.012f, 0.013f, 0.016f));
		UStaticMeshComponent* Suelo = Pieza(FVector(0, 0, -21.f), FRotator::ZeroRotator, FVector(31.f, 31.f, 0.02f), MatSuelo);
		if (Cil) { Suelo->SetStaticMesh(Cil); }
	}
	// exposicion fija y algo de vineta: el estudio se queda oscuro y el coche destaca
	{
		UPostProcessComponent* PP = NewObject<UPostProcessComponent>(this);
		PP->SetupAttachment(Raiz);
		PP->bUnbound = true;
		PP->Priority = 10.f;
		FPostProcessSettings& S = PP->Settings;
		S.bOverride_AutoExposureMinBrightness = true;
		S.bOverride_AutoExposureMaxBrightness = true;
		S.bOverride_AutoExposureBias = true;
		S.AutoExposureMinBrightness = 4.6f;
		S.AutoExposureMaxBrightness = 4.6f;
		S.AutoExposureBias = 0.f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.65f;
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 1.2f;
		PP->RegisterComponent();
	}
	// techo oscuro para que no se vea el cielo
	Pieza(FVector(0, 0, 1500.f), FRotator::ZeroRotator, FVector(34.f, 34.f, 0.2f), MatPared);
	// focos cenitales suaves sobre el coche
	for (int32 k = 0; k < 2; ++k)
	{
		USpotLightComponent* F = NewObject<USpotLightComponent>(this);
		F->SetupAttachment(Raiz);
		F->SetRelativeLocationAndRotation(FVector(-350.f, k ? 300.f : -300.f, 900.f), (FVector(0, 0, 60.f) - FVector(-350.f, k ? 300.f : -300.f, 900.f)).Rotation());
		F->SetIntensityUnits(ELightUnits::Candelas);
		F->SetIntensity(9000.f);
		F->SetAttenuationRadius(2500.f);
		F->SetOuterConeAngle(32.f);
		F->SetInnerConeAngle(16.f);
		F->SetLightColor(FLinearColor(1.f, 0.97f, 0.92f));
		F->RegisterComponent();
	}
}

void AExhibidorCoche::SetColorTema(const FLinearColor& Color)
{
	ColorTema = Color;
}

void AExhibidorCoche::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Giratorio->AddLocalRotation(FRotator(0.f, VelocidadGiro * DeltaSeconds, 0.f));
	// el aro "respira" despacio
	Tiempo += DeltaSeconds;
	// transicion suave al color del equipo elegido
	ColorActual = FMath::Lerp(ColorActual, ColorTema, FMath::Clamp(DeltaSeconds * 4.f, 0.f, 1.f));
	if (MatAnillo)
	{
		MatAnillo->SetScalarParameterValue(TEXT("Brillo"), 6.f + 3.f * FMath::Sin(Tiempo * 1.6f));
		MatAnillo->SetVectorParameterValue(TEXT("Color"), ColorActual);
	}
	if (MatTiras)
	{
		MatTiras->SetVectorParameterValue(TEXT("Color"), ColorActual);
		MatTiras->SetScalarParameterValue(TEXT("Brillo"), 9.f + 2.f * FMath::Sin(Tiempo * 2.2f));
	}
	if (LuzCian)
	{
		LuzCian->SetLightColor(ColorActual);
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
	if (ACocheF1* F1 = Cast<ACocheF1>(CocheMostrado))
	{
		F1->MontarRuedasPack();   // las mismas ruedas del pack que en carrera
	}
	CocheMostrado->SetActorTransform(Giratorio->GetComponentTransform());
	CocheMostrado->AttachToComponent(Giratorio, FAttachmentTransformRules::KeepWorldTransform);
	if (UMaterialInterface* Pintura = Info.Pintura.LoadSynchronous())
	{
		CocheMostrado->AplicarPintura(Pintura);
	}
}
