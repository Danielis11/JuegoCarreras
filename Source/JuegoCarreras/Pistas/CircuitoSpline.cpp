#include "Pistas/CircuitoSpline.h"
#include "Carrera/CarreraCheckpoint.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	template <typename T>
	T* CargarPorDefecto(const TCHAR* Ruta)
	{
		ConstructorHelpers::FObjectFinder<T> Buscador(Ruta);
		return Buscador.Succeeded() ? Buscador.Object : nullptr;
	}

	FVector TamanoMalla(const UStaticMesh* Malla)
	{
		return Malla ? Malla->GetBounds().BoxExtent * 2.f : FVector(100.f);
	}
}

ACircuitoSpline::ACircuitoSpline()
{
	PrimaryActorTick.bCanEverTick = false;

	Ruta = CreateDefaultSubobject<USplineComponent>(TEXT("Ruta"));
	RootComponent = Ruta;
	Ruta->SetMobility(EComponentMobility::Static);

	// Circuito por defecto (metros): recta de salida, horquilla, una "S" y curvas rapidas.
	const FVector2D Puntos[] = {
		{0, 0}, {150, 0}, {230, 30}, {260, 100}, {220, 170}, {140, 180}, {90, 140},
		{40, 170}, {-40, 200}, {-120, 170}, {-150, 90}, {-110, 30}, {-60, 0}
	};
	Ruta->ClearSplinePoints(false);
	for (const FVector2D& P : Puntos)
	{
		Ruta->AddSplinePoint(FVector(P.X * 100.f, P.Y * 100.f, 0.f), ESplineCoordinateSpace::Local, false);
	}
	Ruta->SetClosedLoop(true, false);
	Ruta->UpdateSpline();

	auto CrearISM = [this](const TCHAR* Nombre, bool bColision)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Nombre);
		C->SetupAttachment(Ruta);
		C->SetMobility(EComponentMobility::Static);
		C->SetCollisionProfileName(bColision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		return C;
	};
	auto CrearHISM = [this](const TCHAR* Nombre, bool bColision, int32 CullInicio, int32 CullFin)
	{
		UHierarchicalInstancedStaticMeshComponent* C = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(Nombre);
		C->SetupAttachment(Ruta);
		C->SetMobility(EComponentMobility::Static);
		C->SetCollisionProfileName(bColision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		C->SetCullDistances(CullInicio, CullFin);
		return C;
	};

	Barreras = CrearISM(TEXT("Barreras"), true);
	Postes = CrearISM(TEXT("Postes"), true);
	Lamparas = CrearISM(TEXT("Lamparas"), false);
	ArcoMeta = CrearISM(TEXT("ArcoMeta"), true);
	PancartaMeta = CrearISM(TEXT("PancartaMeta"), false);
	Troncos = CrearHISM(TEXT("Troncos"), true, 0, 0);
	CopasPino = CrearHISM(TEXT("CopasPino"), false, 0, 0);
	CopasRedondas = CrearHISM(TEXT("CopasRedondas"), false, 0, 0);
	Arbustos = CrearHISM(TEXT("Arbustos"), false, 20000, 26000);
	Rocas = CrearHISM(TEXT("Rocas"), true, 0, 0);

	MallaPista = CargarPorDefecto<UStaticMesh>(TEXT("/Game/Track/SM_Track_10M.SM_Track_10M"));
	MallaBloque = CargarPorDefecto<UStaticMesh>(TEXT("/Game/LevelPrototyping/Meshes/SM_Cube.SM_Cube"));
	MallaTronco = CargarPorDefecto<UStaticMesh>(TEXT("/Game/StarterContent/Shapes/Shape_Cylinder.Shape_Cylinder"));
	MallaCopaPino = CargarPorDefecto<UStaticMesh>(TEXT("/Game/StarterContent/Shapes/Shape_Cone.Shape_Cone"));
	MallaCopaRedonda = CargarPorDefecto<UStaticMesh>(TEXT("/Game/StarterContent/Shapes/Shape_Sphere.Shape_Sphere"));
	MallaArbusto = CargarPorDefecto<UStaticMesh>(TEXT("/Game/StarterContent/Props/SM_Bush.SM_Bush"));
	MallaRoca = CargarPorDefecto<UStaticMesh>(TEXT("/Game/StarterContent/Props/SM_Rock.SM_Rock"));
	MaterialTronco = CargarPorDefecto<UMaterialInterface>(TEXT("/Game/StarterContent/Materials/M_Wood_Walnut.M_Wood_Walnut"));
	MaterialBarrera = CargarPorDefecto<UMaterialInterface>(TEXT("/Game/StarterContent/Materials/M_Metal_Burnished_Steel.M_Metal_Burnished_Steel"));
	MaterialPoste = CargarPorDefecto<UMaterialInterface>(TEXT("/Game/StarterContent/Materials/M_Metal_Steel.M_Metal_Steel"));
	MaterialMeta = CargarPorDefecto<UMaterialInterface>(TEXT("/Game/StarterContent/Materials/M_Ceramic_Tile_Checker.M_Ceramic_Tile_Checker"));
}

float ACircuitoSpline::GetAnchoPista() const
{
	const float AnchoMalla = MallaPista ? MallaPista->GetBounds().BoxExtent.Y * 2.f : 1000.f;
	return AnchoMalla * EscalaAncho;
}

void ACircuitoSpline::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// Materiales creados por Scripts/crear_escenarios.py (si aun no se asignaron)
	auto CargarSiFalta = [](TObjectPtr<UMaterialInterface>& Destino, const TCHAR* Ruta)
	{
		if (!Destino)
		{
			Destino = LoadObject<UMaterialInterface>(nullptr, Ruta, nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
	};
	CargarSiFalta(MaterialAsfalto, TEXT("/Game/JuegoCarreras/Materiales/M_Asfalto.M_Asfalto"));
	CargarSiFalta(MaterialHojas, TEXT("/Game/JuegoCarreras/Materiales/M_Hojas.M_Hojas"));
	CargarSiFalta(MaterialLampara, TEXT("/Game/JuegoCarreras/Materiales/M_Lampara.M_Lampara"));

	ConstruirPista();
	ConstruirBarreras();
	ConstruirFarolas();
	ConstruirArcoMeta();
	ConstruirDecorado();
}

void ACircuitoSpline::PuntoEnRuta(float Distancia, FVector& OutPos, FVector& OutDir, FVector& OutDerecha) const
{
	OutPos = Ruta->GetLocationAtDistanceAlongSpline(Distancia, ESplineCoordinateSpace::Local);
	OutDir = Ruta->GetDirectionAtDistanceAlongSpline(Distancia, ESplineCoordinateSpace::Local).GetSafeNormal2D();
	OutDerecha = FVector::CrossProduct(FVector::UpVector, OutDir).GetSafeNormal();
}

FTransform ACircuitoSpline::TransformCentrado(const UStaticMesh* Malla, const FVector& Centro, float Yaw, const FVector& Escala)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	const FVector Origen = Malla ? Malla->GetBounds().Origin : FVector::ZeroVector;
	return FTransform(Rot, Centro - Rot.RotateVector(Origen * Escala), Escala);
}

FTransform ACircuitoSpline::TransformApoyado(const UStaticMesh* Malla, const FVector& Punto, float Yaw, const FVector& Escala)
{
	const FRotator Rot(0.f, Yaw, 0.f);
	const FBoxSphereBounds B = Malla ? Malla->GetBounds() : FBoxSphereBounds(FVector::ZeroVector, FVector(50.f), 50.f);
	FVector Ajuste = Rot.RotateVector(FVector(B.Origin.X, B.Origin.Y, 0.f) * Escala);
	Ajuste.Z = (B.Origin.Z - B.BoxExtent.Z) * Escala.Z;
	return FTransform(Rot, Punto - Ajuste, Escala);
}

// ------------------------------------------------------------------ Pista

void ACircuitoSpline::ConstruirPista()
{
	if (!MallaPista)
	{
		return;
	}

	const FBoxSphereBounds B = MallaPista->GetBounds();
	const float TopeZ = B.Origin.Z + B.BoxExtent.Z;
	// Centra la malla en el eje lateral y deja su superficie a AlturaSuperficie
	const FVector2D Desplazamiento(-B.Origin.Y * EscalaAncho, AlturaSuperficie - TopeZ);

	const float Longitud = Ruta->GetSplineLength();
	const int32 N = FMath::Max(3, FMath::CeilToInt(Longitud / LargoSegmento));
	const float Paso = Longitud / N;

	for (int32 i = 0; i < N; ++i)
	{
		const float D0 = Paso * i;
		const float D1 = (i == N - 1) ? Longitud : Paso * (i + 1);

		const FVector P0 = Ruta->GetLocationAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local);
		const FVector P1 = Ruta->GetLocationAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local);
		const FVector T0 = Ruta->GetDirectionAtDistanceAlongSpline(D0, ESplineCoordinateSpace::Local) * Paso;
		const FVector T1 = Ruta->GetDirectionAtDistanceAlongSpline(D1, ESplineCoordinateSpace::Local) * Paso;

		USplineMeshComponent* Tramo = NewObject<USplineMeshComponent>(this);
		Tramo->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Tramo->SetMobility(EComponentMobility::Static);
		Tramo->SetStaticMesh(MallaPista);
		Tramo->SetForwardAxis(ESplineMeshAxis::X, false);
		Tramo->SetSplineUpDir(FVector::UpVector, false);
		Tramo->SetStartScale(FVector2D(EscalaAncho, 1.f), false);
		Tramo->SetEndScale(FVector2D(EscalaAncho, 1.f), false);
		Tramo->SetStartOffset(Desplazamiento, false);
		Tramo->SetEndOffset(Desplazamiento, false);
		Tramo->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		if (MaterialAsfalto && IndiceMaterialAsfalto >= 0)
		{
			Tramo->SetMaterial(IndiceMaterialAsfalto, MaterialAsfalto);
		}
		Tramo->SetupAttachment(Ruta);
		Tramo->RegisterComponent();
		Tramo->SetStartAndEnd(P0, T0, P1, T1, true);
	}
}

// ------------------------------------------------------------------ Barreras

void ACircuitoSpline::ConstruirBarreras()
{
	Barreras->ClearInstances();
	if (!bBarreras || !MallaBloque)
	{
		return;
	}
	Barreras->SetStaticMesh(MallaBloque);
	if (MaterialBarrera)
	{
		Barreras->SetMaterial(0, MaterialBarrera);
	}

	const FVector Tam = TamanoMalla(MallaBloque);
	const float Longitud = Ruta->GetSplineLength();
	const int32 N = FMath::Max(4, FMath::CeilToInt(Longitud / 400.f));
	const float Paso = Longitud / N;
	const float Distancia = GetAnchoPista() * 0.5f + SeparacionBarrera;

	for (int32 i = 0; i < N; ++i)
	{
		FVector Pos, Dir, Der;
		PuntoEnRuta(Paso * (i + 0.5f), Pos, Dir, Der);
		const float Yaw = Dir.Rotation().Yaw;
		const FVector Escala(Paso * 1.15f / Tam.X, 60.f / Tam.Y, 90.f / Tam.Z);
		for (const float Lado : { -1.f, 1.f })
		{
			Barreras->AddInstance(TransformApoyado(MallaBloque, Pos + Der * Lado * Distancia, Yaw, Escala));
		}
	}
}

// ------------------------------------------------------------------ Farolas

void ACircuitoSpline::ConstruirFarolas()
{
	Postes->ClearInstances();
	Lamparas->ClearInstances();
	if (!bFarolas || !MallaTronco || !MallaCopaRedonda)
	{
		return;
	}

	Postes->SetStaticMesh(MallaTronco);
	Lamparas->SetStaticMesh(MallaCopaRedonda);
	if (MaterialPoste)
	{
		Postes->SetMaterial(0, MaterialPoste);
	}
	if (MaterialLampara)
	{
		Lamparas->SetMaterial(0, MaterialLampara);
	}

	const FVector TamPoste = TamanoMalla(MallaTronco);
	const FVector TamLampara = TamanoMalla(MallaCopaRedonda);
	const float Longitud = Ruta->GetSplineLength();
	const int32 N = FMath::Max(1, FMath::FloorToInt(Longitud / DistanciaFarolas));
	const float Paso = Longitud / N;
	const float Distancia = GetAnchoPista() * 0.5f + SeparacionBarrera + 150.f;
	const float AltoPoste = 800.f;

	for (int32 i = 0; i < N; ++i)
	{
		FVector Pos, Dir, Der;
		PuntoEnRuta(Paso * (i + 0.25f), Pos, Dir, Der);
		const float Lado = (i % 2 == 0) ? 1.f : -1.f;
		const FVector Base = Pos + Der * Lado * Distancia;
		const FVector HaciaPista = -Der * Lado;

		Postes->AddInstance(TransformApoyado(MallaTronco, Base, 0.f, FVector(25.f / TamPoste.X, 25.f / TamPoste.Y, AltoPoste / TamPoste.Z)));
		const FVector Cabeza = Base + HaciaPista * 60.f + FVector(0.f, 0.f, AltoPoste);
		Lamparas->AddInstance(TransformCentrado(MallaCopaRedonda, Cabeza, 0.f, FVector(70.f) / TamLampara));

		UPointLightComponent* Luz = NewObject<UPointLightComponent>(this);
		Luz->CreationMethod = EComponentCreationMethod::UserConstructionScript;
		Luz->SetupAttachment(Ruta);
		Luz->SetRelativeLocation(Cabeza + HaciaPista * 150.f - FVector(0.f, 0.f, 60.f));
		Luz->SetIntensityUnits(ELightUnits::Candelas);
		Luz->SetIntensity(0.f);
		Luz->SetAttenuationRadius(3200.f);
		Luz->SetLightColor(FLinearColor(1.f, 0.78f, 0.5f));
		Luz->SetCastShadows(false);
		Luz->RegisterComponent();
	}
}

void ACircuitoSpline::SetLucesEncendidas(bool bEncendidas)
{
	TInlineComponentArray<UPointLightComponent*> Luces(this);
	for (UPointLightComponent* Luz : Luces)
	{
		Luz->SetIntensity(bEncendidas ? IntensidadFarola : 0.f);
	}
}

// ------------------------------------------------------------------ Meta

void ACircuitoSpline::ConstruirArcoMeta()
{
	ArcoMeta->ClearInstances();
	PancartaMeta->ClearInstances();
	if (!MallaBloque)
	{
		return;
	}
	ArcoMeta->SetStaticMesh(MallaBloque);
	PancartaMeta->SetStaticMesh(MallaBloque);
	if (MaterialPoste)
	{
		ArcoMeta->SetMaterial(0, MaterialPoste);
	}
	if (MaterialMeta)
	{
		PancartaMeta->SetMaterial(0, MaterialMeta);
	}

	const FVector Tam = TamanoMalla(MallaBloque);
	FVector Pos, Dir, Der;
	PuntoEnRuta(0.f, Pos, Dir, Der);
	const float Yaw = Dir.Rotation().Yaw;
	const float Ancho = GetAnchoPista();
	const float MedioVano = Ancho * 0.5f + 200.f;
	const float Alto = 650.f;

	for (const float Lado : { -1.f, 1.f })
	{
		ArcoMeta->AddInstance(TransformApoyado(MallaBloque, Pos + Der * Lado * MedioVano, Yaw, FVector(60.f / Tam.X, 60.f / Tam.Y, Alto / Tam.Z)));
	}
	// Pancarta a cuadros arriba
	PancartaMeta->AddInstance(TransformApoyado(MallaBloque, Pos + FVector(0.f, 0.f, Alto), Yaw,
		FVector(60.f / Tam.X, (MedioVano * 2.f + 60.f) / Tam.Y, 150.f / Tam.Z)));
	// Linea a cuadros en el suelo
	PancartaMeta->AddInstance(TransformApoyado(MallaBloque, Pos + FVector(0.f, 0.f, AlturaSuperficie + 0.5f), Yaw,
		FVector(150.f / Tam.X, Ancho / Tam.Y, 1.f / Tam.Z)));
}

// ------------------------------------------------------------------ Decorado

void ACircuitoSpline::ConstruirDecorado()
{
	Troncos->ClearInstances();
	CopasPino->ClearInstances();
	CopasRedondas->ClearInstances();
	Arbustos->ClearInstances();
	Rocas->ClearInstances();

	auto Preparar = [](UInstancedStaticMeshComponent* C, UStaticMesh* Malla, UMaterialInterface* Mat)
	{
		C->SetStaticMesh(Malla);
		if (Mat)
		{
			C->SetMaterial(0, Mat);
		}
	};
	Preparar(Troncos, MallaTronco, MaterialTronco);
	Preparar(CopasPino, MallaCopaPino, MaterialHojas);
	Preparar(CopasRedondas, MallaCopaRedonda, MaterialHojas);
	Preparar(Arbustos, MallaArbusto, nullptr);
	Preparar(Rocas, MallaRoca, nullptr);

	const float Longitud = Ruta->GetSplineLength();
	FBox Caja(ForceInit);
	for (float D = 0.f; D < Longitud; D += 500.f)
	{
		Caja += Ruta->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::Local);
	}
	Caja = Caja.ExpandBy(FVector(MargenDecorado, MargenDecorado, 0.f));

	FRandomStream Azar(Semilla);
	const FTransform AlMundo = GetActorTransform();
	const float Borde = GetAnchoPista() * 0.5f + SeparacionBarrera;

	auto BuscarSitio = [&](float Libre, FVector& Out) -> bool
	{
		for (int32 Intento = 0; Intento < 12; ++Intento)
		{
			const FVector P(Azar.FRandRange(Caja.Min.X, Caja.Max.X), Azar.FRandRange(Caja.Min.Y, Caja.Max.Y), 0.f);
			const FVector Cercano = Ruta->FindLocationClosestToWorldLocation(AlMundo.TransformPosition(P), ESplineCoordinateSpace::Local);
			if (FVector::Dist2D(P, Cercano) >= Libre)
			{
				Out = P;
				return true;
			}
		}
		return false;
	};

	const FVector TamTronco = TamanoMalla(MallaTronco);
	const FVector TamPino = TamanoMalla(MallaCopaPino);
	const FVector TamRedonda = TamanoMalla(MallaCopaRedonda);

	// Arboles: tronco + copa de pino (cono) o redonda (esfera)
	for (int32 i = 0; i < NumeroArboles && MallaTronco; ++i)
	{
		FVector P;
		if (!BuscarSitio(Borde + DistanciaLibre, P))
		{
			continue;
		}
		const float S = Azar.FRandRange(0.7f, 1.5f);
		const float Yaw = Azar.FRandRange(0.f, 360.f);
		const bool bPino = Azar.FRand() < 0.55f;
		const float AltoTronco = (bPino ? 350.f : 300.f) * S;

		Troncos->AddInstance(TransformApoyado(MallaTronco, P, Yaw, FVector(45.f * S / TamTronco.X, 45.f * S / TamTronco.Y, AltoTronco / TamTronco.Z)));
		if (bPino && MallaCopaPino)
		{
			CopasPino->AddInstance(TransformApoyado(MallaCopaPino, P + FVector(0.f, 0.f, 200.f * S), Yaw,
				FVector(420.f * S / TamPino.X, 420.f * S / TamPino.Y, 750.f * S / TamPino.Z)));
		}
		else if (MallaCopaRedonda)
		{
			CopasRedondas->AddInstance(TransformCentrado(MallaCopaRedonda, P + FVector(0.f, 0.f, AltoTronco + 160.f * S), Yaw,
				FVector(480.f * S / TamRedonda.X, 480.f * S / TamRedonda.Y, 420.f * S / TamRedonda.Z)));
		}
	}

	for (int32 i = 0; i < NumeroArbustos && MallaArbusto; ++i)
	{
		FVector P;
		if (BuscarSitio(Borde + 250.f, P))
		{
			Arbustos->AddInstance(TransformApoyado(MallaArbusto, P, Azar.FRandRange(0.f, 360.f), FVector(Azar.FRandRange(0.7f, 1.7f))));
		}
	}

	for (int32 i = 0; i < NumeroRocas && MallaRoca; ++i)
	{
		FVector P;
		if (BuscarSitio(Borde + DistanciaLibre, P))
		{
			Rocas->AddInstance(TransformApoyado(MallaRoca, P - FVector(0.f, 0.f, 25.f), Azar.FRandRange(0.f, 360.f), FVector(Azar.FRandRange(0.4f, 1.4f))));
		}
	}
}

// ------------------------------------------------------------------ Elementos de carrera

void ACircuitoSpline::GenerarElementosCarrera()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	Modify();

	for (AActor* A : ElementosGenerados)
	{
		if (IsValid(A))
		{
			A->Destroy();
		}
	}
	ElementosGenerados.Reset();

	const float Longitud = Ruta->GetSplineLength();
	const float Ancho = GetAnchoPista();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	auto Muestra = [this](float D, FVector& Pos, FRotator& Rot, FVector& Der)
	{
		Pos = Ruta->GetLocationAtDistanceAlongSpline(D, ESplineCoordinateSpace::World);
		const FVector Dir = Ruta->GetDirectionAtDistanceAlongSpline(D, ESplineCoordinateSpace::World).GetSafeNormal2D();
		Rot = FRotator(0.f, Dir.Rotation().Yaw, 0.f);
		Der = FVector::CrossProduct(FVector::UpVector, Dir).GetSafeNormal();
	};

	for (int32 i = 0; i < NumeroCheckpoints; ++i)
	{
		FVector Pos, Der;
		FRotator Rot;
		Muestra(Longitud * i / NumeroCheckpoints, Pos, Rot, Der);
		ACarreraCheckpoint* C = World->SpawnActor<ACarreraCheckpoint>(ACarreraCheckpoint::StaticClass(), Pos + FVector(0.f, 0.f, 250.f), Rot, Params);
		if (C)
		{
			C->Indice = i;
			C->SetMedioAncho(Ancho * 0.5f + SeparacionBarrera);
#if WITH_EDITOR
			C->SetActorLabel(i == 0 ? TEXT("Meta") : *FString::Printf(TEXT("Checkpoint_%02d"), i));
#endif
			ElementosGenerados.Add(C);
		}
	}

	// Salida 25 m antes de la meta
	APlayerStart* Salida = nullptr;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		Salida = *It;
		break;
	}
	if (!Salida)
	{
		Salida = World->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Params);
	}
	if (Salida)
	{
		FVector Pos, Der;
		FRotator Rot;
		Muestra(Longitud - 2500.f, Pos, Rot, Der);
		Salida->Modify();
		Salida->SetActorLocationAndRotation(Pos + FVector(0.f, 0.f, 120.f), Rot);
#if WITH_EDITOR
		Salida->SetActorLabel(TEXT("Salida"));
#endif
	}

	MarkPackageDirty();
}

void ACircuitoSpline::EstablecerTrazado(const TArray<FVector>& PuntosMetros)
{
	if (PuntosMetros.Num() < 3)
	{
		return;
	}
	Modify();
	Ruta->Modify();
	Ruta->ClearSplinePoints(false);
	for (const FVector& P : PuntosMetros)
	{
		Ruta->AddSplinePoint(P * 100.f, ESplineCoordinateSpace::Local, false);
	}
	Ruta->SetClosedLoop(true, false);
	Ruta->UpdateSpline();
	Ruta->bSplineHasBeenEdited = true;
#if WITH_EDITOR
	RerunConstructionScripts();
#else
	OnConstruction(GetActorTransform());
#endif
}
