#include "Pistas/TrazadoPista.h"
#include "Pistas/CircuitoSpline.h"
#include "Carrera/CarreraCheckpoint.h"

#include "Components/SplineComponent.h"
#include "EngineUtils.h"

ATrazadoPista::ATrazadoPista()
{
	Linea = CreateDefaultSubobject<USplineComponent>(TEXT("Linea"));
	RootComponent = Linea;
	Linea->SetClosedLoop(true);
	SetActorHiddenInGame(true);
}

void ATrazadoPista::EstablecerPuntos(const TArray<FVector>& Puntos)
{
	Modify();
	Linea->ClearSplinePoints(false);
	for (const FVector& P : Puntos)
	{
		Linea->AddSplinePoint(P, ESplineCoordinateSpace::World, false);
	}
	Linea->SetClosedLoop(!bEsCarrilBoxes, false);
	Linea->UpdateSpline();
}

static void Muestrear(const USplineComponent* S, float Paso, TArray<FVector>& Out)
{
	const float Largo = S->GetSplineLength();
	const int32 N = FMath::Max(8, FMath::CeilToInt(Largo / Paso));
	// abierta: incluye el ultimo punto
	for (int32 i = 0; i < N + (S->IsClosedLoop() ? 0 : 1); ++i)
	{
		Out.Add(S->GetLocationAtDistanceAlongSpline(Largo * i / N, ESplineCoordinateSpace::World));
	}
}

bool ATrazadoPista::ObtenerTrazado(UWorld* Mundo, TArray<FVector>& OutPuntos, float& OutMedioAncho, float Paso)
{
	OutPuntos.Reset();
	OutMedioAncho = 600.f;
	if (!Mundo)
	{
		return false;
	}
	for (TActorIterator<ATrazadoPista> It(Mundo); It; ++It)
	{
		if (!It->bEsCarrilBoxes && It->Linea && It->Linea->GetNumberOfSplinePoints() > 2)
		{
			Muestrear(It->Linea, Paso, OutPuntos);
			OutMedioAncho = It->MedioAnchoAsfalto;
			return true;
		}
	}
	for (TActorIterator<ACircuitoSpline> It(Mundo); It; ++It)
	{
		if (It->GetRuta() && It->GetRuta()->GetNumberOfSplinePoints() > 2)
		{
			Muestrear(It->GetRuta(), Paso, OutPuntos);
			OutMedioAncho = It->GetMedioAnchoAsfalto();
			return true;
		}
	}
	// Ultimo recurso: los checkpoints en orden, unidos con una spline suave
	TArray<ACarreraCheckpoint*> Cps;
	for (TActorIterator<ACarreraCheckpoint> It(Mundo); It; ++It)
	{
		Cps.Add(*It);
	}
	if (Cps.Num() < 3)
	{
		return false;
	}
	Cps.Sort([](const ACarreraCheckpoint& A, const ACarreraCheckpoint& B) { return A.Indice < B.Indice; });
	USplineComponent* Temp = NewObject<USplineComponent>(GetTransientPackage());
	Temp->ClearSplinePoints(false);
	for (const ACarreraCheckpoint* C : Cps)
	{
		Temp->AddSplinePoint(C->GetActorLocation(), ESplineCoordinateSpace::World, false);
	}
	Temp->SetClosedLoop(true, false);
	Temp->UpdateSpline();
	Muestrear(Temp, Paso, OutPuntos);
	return true;
}

bool ATrazadoPista::ObtenerCarrilBoxes(UWorld* Mundo, TArray<FVector>& OutPuntos, float Paso)
{
	OutPuntos.Reset();
	if (!Mundo)
	{
		return false;
	}
	for (TActorIterator<ATrazadoPista> It(Mundo); It; ++It)
	{
		if (It->bEsCarrilBoxes && It->Linea && It->Linea->GetNumberOfSplinePoints() > 1)
		{
			Muestrear(It->Linea, Paso, OutPuntos);
			return true;
		}
	}
	return false;
}
