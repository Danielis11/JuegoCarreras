#include "Pistas/LucesPista.h"
#include "Pistas/TrazadoPista.h"
#include "Mundo/CicloDia.h"
#include "JuegoCarreras.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/Material.h"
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
	Postes = CrearISM(TEXT("Postes"), Cilindro.Object, false);   // sin sombra: los mastiles de 24 m pintaban franjas negras en la pista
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

	// Ningun mastil puede quedar sobre el asfalto de OTRO tramo (donde el circuito pasa cerca de si mismo)
	// ni en el carril de boxes: se mide contra todo el trazado, no solo contra el punto de al lado.
	TArray<FVector> Carril;
	ATrazadoPista::ObtenerCarrilBoxes(GetWorld(), Carril);
	const float Libre = MedioAncho + 450.f;
	// el suelo bajo el mastil no puede ser asfalto (en las rectas anchas, como la parrilla de Spa, el ancho
	// medio del circuito se queda corto y el mastil caia en la pista)
	FCollisionQueryParams Fino(SCENE_QUERY_STAT(LucesPistaSuelo), true);
	Fino.bReturnFaceIndex = true;
	auto SobreAsfalto = [&](const FVector& B)
	{
		TArray<FHitResult> Hits;
		GetWorld()->LineTraceMultiByObjectType(Hits, B + FVector(0, 0, 3000.f), B - FVector(0, 0, 3000.f), Estatico, Fino);
		for (const FHitResult& H : Hits)
		{
			UPrimitiveComponent* Comp = H.GetComponent();
			int32 Seccion = 0;
			UMaterialInterface* Mat = Comp ? Comp->GetMaterialFromCollisionFaceIndex(H.FaceIndex, Seccion) : nullptr;
			if (!Mat)
			{
				continue;
			}
			const FString Nombre = Mat->GetName() + TEXT(" ") + (Mat->GetBaseMaterial() ? Mat->GetBaseMaterial()->GetName() : FString());
			for (const TCHAR* Clave : { TEXT("asph"), TEXT("Asfalto"), TEXT("groove"), TEXT("Goma"), TEXT("road"), TEXT("tarmac"), TEXT("pitlane") })
			{
				if (Nombre.Contains(Clave))
				{
					return true;
				}
			}
		}
		return false;
	};
	auto SitioLibre = [&](const FVector& B)
	{
		for (const FVector& Q : Puntos)
		{
			if (FVector::DistSquared2D(B, Q) < Libre * Libre)
			{
				return false;
			}
		}
		for (const FVector& Q : Carril)
		{
			if (FVector::DistSquared2D(B, Q) < 1100.f * 1100.f)
			{
				return false;
			}
		}
		return true;
	};

	float Acumulado = Separacion * 0.5f;
	int32 Lado = 1;
	int32 Descartadas = 0;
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
		bool bPuesta = false;
		// primero en su lado; si alli no cabe, en el otro
		for (int32 Intento = 0; Intento < 2 && !bPuesta; ++Intento)
		{
			const FVector Fuera = FVector::CrossProduct(FVector::UpVector, Tangente).GetSafeNormal() * (Intento == 0 ? Lado : -Lado);
			// detras del primer muro o valla (como en los circuitos de noche); si no hay, a DistanciaBorde del asfalto
			float Distancia = MedioAncho + DistanciaBorde;
			const FVector Ojo = P + FVector(0, 0, 200.f);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, Ojo, Ojo + Fuera * (Distancia + 1500.f), Estatico, Params)
				&& Hit.Distance > MedioAncho * 0.85f)
			{
				Distancia = Hit.Distance + 300.f;
			}
			for (float Extra = 0.f; Extra <= 2400.f && !bPuesta; Extra += 300.f)
			{
				FVector Base = P + Fuera * (Distancia + Extra);
				if (!SitioLibre(Base) || SobreAsfalto(Base))
				{
					continue;
				}
				if (GetWorld()->LineTraceSingleByObjectType(Hit, Base + FVector(0, 0, 4000.f), Base - FVector(0, 0, 4000.f), Estatico, Params))
				{
					Base.Z = Hit.ImpactPoint.Z;
				}
				else
				{
					Base.Z = P.Z;
				}
				AnadirTorre(Base, -Fuera);
				bPuesta = true;
			}
		}
		Descartadas += bPuesta ? 0 : 1;
	}
	UE_LOG(LogCarreras, Display, TEXT("Luces de pista: %d mastiles (%d sitios sin hueco fuera de la pista)"), Focos.Num(), Descartadas);
}

void ALucesPista::AnadirTorre(const FVector& Base, const FVector& HaciaPista)
{
	// Mastil alto de iluminacion, como en los circuitos nocturnos: poste fino de ~24 m y arriba un
	// travesano con dos filas de proyectores mirando a la pista.
	const float Yaw = HaciaPista.Rotation().Yaw;
	const float H = AlturaTorre;
	const FVector Lateral = FVector::CrossProduct(FVector::UpVector, HaciaPista).GetSafeNormal();
	Postes->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, H * 0.5f), FVector(0.32f, 0.32f, H / 100.f)), true);
	// base de hormigon
	Postes->AddInstance(FTransform(FRotator::ZeroRotator, Base + FVector(0, 0, 40.f), FVector(0.9f, 0.9f, 0.8f)), true);
	const FVector Cabeza = Base + FVector(0, 0, H) + HaciaPista * 40.f;
	// travesano (oscuro, del mismo material que el poste)
	Postes->AddInstance(FTransform(FRotator(0.f, Yaw + 90.f, 90.f), Cabeza + FVector(0, 0, -10.f), FVector(0.18f, 0.18f, 3.4f)), true);
	for (int32 Fila = 0; Fila < 2; ++Fila)
	{
		for (int32 k = -2; k <= 2; ++k)
		{
			const FVector Pos = Cabeza + Lateral * (k * 62.f) + FVector(0, 0, Fila * 60.f);
			Cabezas->AddInstance(FTransform(FRotator(-35.f, Yaw, 0.f), Pos, FVector(0.18f, 0.5f, 0.42f)), true);
		}
	}

	USpotLightComponent* Foco = NewObject<USpotLightComponent>(this);
	Foco->SetupAttachment(RootComponent);
	Foco->SetMobility(EComponentMobility::Movable);
	Foco->SetWorldLocationAndRotation(Cabeza + HaciaPista * 40.f, FRotator(-52.f, Yaw, 0.f));
	Foco->SetIntensityUnits(ELightUnits::Candelas);
	Foco->SetIntensity(Intensidad);
	Foco->SetLightColor(ColorLuz);
	Foco->SetAttenuationRadius(Alcance);
	Foco->SetInnerConeAngle(38.f);
	Foco->SetOuterConeAngle(72.f);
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
