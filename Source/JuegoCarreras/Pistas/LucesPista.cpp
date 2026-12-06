#include "Pistas/LucesPista.h"
#include "Pistas/TrazadoPista.h"
#include "Mundo/CicloDia.h"
#include "JuegoCarreras.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ALucesPista::ALucesPista()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cilindro(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cubo(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatPoste(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatLuz(TEXT("/Game/JuegoCarreras/Materiales/M_LuzEmisiva.M_LuzEmisiva"));

	auto CrearISM = [this](const TCHAR* Nombre, UStaticMesh* Malla, bool bSombra)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Nombre);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Malla);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(bSombra);
		C->SetMobility(EComponentMobility::Movable);
		return C;
	};
	Postes = CrearISM(TEXT("Postes"), Cilindro.Object, true);
	Cabezas = CrearISM(TEXT("Cabezas"), Cubo.Object, false);
	MaterialPoste = MatPoste.Object;
	MaterialLuz = MatLuz.Object;
}

void ALucesPista::BeginPlay()
{
	Super::BeginPlay();
	Construir();
	const ACicloDia* Ciclo = ACicloDia::Buscar(GetWorld());
	SetEncendidas(Ciclo && Ciclo->EsDeNoche());
}

void ALucesPista::Construir()
{
	TArray<FVector> Puntos;
	float MedioAncho = 600.f;
	if (!ATrazadoPista::ObtenerTrazado(GetWorld(), Puntos, MedioAncho, 500.f) || Puntos.Num() < 4)
	{
		return;
	}

	if (MaterialPoste)
	{
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialPoste, this);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.12f, 0.12f, 0.13f));
		Postes->SetMaterial(0, M);
	}
	if (MaterialLuz)
	{
		MatCabeza = UMaterialInstanceDynamic::Create(MaterialLuz, this);
		MatCabeza->SetVectorParameterValue(TEXT("Color"), ColorLuz);
		Cabezas->SetMaterial(0, MatCabeza);
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(LucesPista), false);
	const FCollisionObjectQueryParams Estatico(ECC_WorldStatic);
	const int32 N = Puntos.Num();
	float Acumulado = Separacion * 0.5f;
	int32 Lado = 1;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector& P = Puntos[i];
		Acumulado += FVector::Dist2D(P, Puntos[(i + N - 1) % N]);
		if (Acumulado < Separacion)
		{
			continue;
		}
		Acumulado = 0.f;
		Lado = -Lado;

		const FVector Tangente = (Puntos[(i + 1) % N] - Puntos[(i + N - 1) % N]).GetSafeNormal2D();
		const FVector Fuera = FVector::CrossProduct(FVector::UpVector, Tangente).GetSafeNormal() * Lado;

		// La torre va detras del primer muro o valla; si no hay, a DistanciaBorde del asfalto
		float Distancia = MedioAncho + DistanciaBorde;
		const FVector Ojo = P + FVector(0, 0, 200.f);
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Ojo, Ojo + Fuera * Distancia, Estatico, Params)
			&& Hit.Distance > MedioAncho * 0.85f)
		{
			Distancia = Hit.Distance + 250.f;
		}
		FVector Base = P + Fuera * Distancia;
		if (GetWorld()->LineTraceSingleByObjectType(Hit, Base + FVector(0, 0, 2500.f), Base - FVector(0, 0, 3000.f), Estatico, Params))
		{
			Base.Z = Hit.ImpactPoint.Z;
		}
		AnadirTorre(Base, -Fuera);
	}
	UE_LOG(LogCarreras, Display, TEXT("Luces de pista: %d torres"), Focos.Num());
}

void ALucesPista::AnadirTorre(const FVector& Base, const FVector& HaciaPista)
{
	const float H = AlturaTorre;
	const float Yaw = HaciaPista.Rotation().Yaw;
	const float LargoBrazo = 420.f;

	// Poste vertical y brazo horizontal hacia la pista (cilindro de 100x100 cm con el pivote en el centro)
	Postes->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, H * 0.5f), FVector(0.35f, 0.35f, H / 100.f)), true);
	Postes->AddInstance(FTransform(FRotator(90.f, Yaw, 0.f), Base + HaciaPista * (LargoBrazo * 0.5f) + FVector(0, 0, H - 30.f),
		FVector(0.18f, 0.18f, LargoBrazo / 100.f)), true);

	// Cabeza del foco (panel emisivo) al final del brazo
	const FVector Cabeza = Base + HaciaPista * LargoBrazo + FVector(0, 0, H - 45.f);
	Cabezas->AddInstance(FTransform(FRotator(-25.f, Yaw, 0.f), Cabeza, FVector(0.9f, 2.2f, 0.25f)), true);

	USpotLightComponent* Foco = NewObject<USpotLightComponent>(this);
	Foco->SetupAttachment(RootComponent);
	Foco->SetMobility(EComponentMobility::Movable);
	Foco->SetWorldLocationAndRotation(Cabeza - FVector(0, 0, 25.f), FRotator(-62.f, Yaw, 0.f));
	Foco->SetIntensityUnits(ELightUnits::Candelas);
	Foco->SetIntensity(Intensidad);
	Foco->SetLightColor(ColorLuz);
	Foco->SetAttenuationRadius(Alcance);
	Foco->SetInnerConeAngle(35.f);
	Foco->SetOuterConeAngle(68.f);
	Foco->SetCastShadows(false);
	Foco->SetVolumetricScatteringIntensity(0.f);
	Foco->SetVisibility(false);
	Foco->RegisterComponent();
	Focos.Add(Foco);
}

void ALucesPista::SetEncendidas(bool bNuevo)
{
	bEncendidas = bNuevo;
	for (USpotLightComponent* Foco : Focos)
	{
		if (Foco)
		{
			Foco->SetVisibility(bEncendidas);
		}
	}
	if (MatCabeza)
	{
		MatCabeza->SetScalarParameterValue(TEXT("Brillo"), bEncendidas ? 40.f : 0.35f);
	}
}
