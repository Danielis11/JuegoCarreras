#include "Carrera/ControladorBot.h"
#include "Carrera/CarreraGameMode.h"
#include "Carrera/ZonaPits.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "Vehiculos/CocheF1.h"

#include "EngineUtils.h"

namespace
{
	constexpr float BatallaBot = 360.f;       // distancia entre ejes de un F1 (cm)
	constexpr float GiroMaximoBot = 22.f;     // grados de las ruedas delanteras a volante completo

	/** Misma curva que ConfigurarF1: cuanto volante queda segun la velocidad. */
	float FactorGiro(float Kmh)
	{
		static const float X[] = { 0.f, 40.f, 90.f, 150.f, 200.f };
		static const float Y[] = { 1.f, 0.65f, 0.38f, 0.24f, 0.18f };
		if (Kmh <= X[0]) return Y[0];
		for (int32 i = 1; i < 5; ++i)
		{
			if (Kmh <= X[i])
			{
				return FMath::Lerp(Y[i - 1], Y[i], (Kmh - X[i - 1]) / (X[i] - X[i - 1]));
			}
		}
		return Y[4];
	}
}

AControladorBot::AControladorBot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	bAttachToPawn = true;
}

FVector AControladorBot::PuntoAdelante(const TArray<FVector>& P, int32 I, float Distancia, bool bCerrada, int32* OutIndice)
{
	const int32 N = P.Num();
	int32 A = I;
	float Resto = Distancia;
	for (int32 Pasos = 0; Pasos < N; ++Pasos)
	{
		int32 B = A + 1;
		if (B >= N)
		{
			if (!bCerrada)
			{
				if (OutIndice) *OutIndice = N - 1;
				return P[N - 1];
			}
			B = 0;
		}
		const float Tramo = FVector::Dist(P[A], P[B]);
		if (Resto <= Tramo && Tramo > 1.f)
		{
			if (OutIndice) *OutIndice = A;
			return FMath::Lerp(P[A], P[B], Resto / Tramo);
		}
		Resto -= Tramo;
		A = B;
	}
	if (OutIndice) *OutIndice = A;
	return P[A];
}

void AControladorBot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	ACarreraVehiculo* Coche = Cast<ACarreraVehiculo>(GetPawn());
	ACarreraGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACarreraGameMode>() : nullptr;
	if (!Coche || !GM || GM->GetTrazado().Num() < 10)
	{
		return;
	}
	const TArray<FVector>& T = GM->GetTrazado();
	const TArray<float>& VelT = GM->GetVelocidadesTrazado();
	const int32 N = T.Num();
	const FVector Pos = Coche->GetActorLocation();
	const float V = Coche->GetVelocity().Size2D();
	ACocheF1* F1 = Cast<ACocheF1>(Coche);

	if (!bHayBox)
	{
		// el box mas cercano al centro del carril
		const TArray<FVector>& Carril = GM->GetCarrilBoxes();
		for (TActorIterator<AZonaPits> It(GetWorld()); It && Carril.Num() > 1; ++It)
		{
			PosicionBox = It->GetActorLocation();
			bHayBox = true;
			break;
		}
	}

	Indice = GM->PuntoTrazadoCercano(Pos, Indice);

	if (!Coche->bPuedeConducir)
	{
		// parrilla o parada en boxes: quieto
		Coche->EntradaAcelerar(0.f);
		Coche->EntradaFrenar(0.f);
		Coche->EntradaDireccion(0.f);
		TiempoAtascado = 0.f;
		return;
	}

	// ---- boxes: decidir si entra
	const TArray<FVector>& Carril = GM->GetCarrilBoxes();
	if (Fase == EFaseBoxes::EnPista && F1 && Carril.Num() > 2 && !Coche->bCarreraTerminada && Coche->VueltaActual > 0
		&& (F1->GetDesgaste() >= DesgasteParaParar || F1->IsPinchado())
		&& FVector::Dist2D(Pos, Carril[0]) < 2500.f
		&& FVector::DotProduct(Carril[1] - Carril[0], Coche->GetActorForwardVector()) > 0.f)
	{
		Fase = EFaseBoxes::PorCarril;
		IndiceCarril = 0;
		bParadaHecha = false;
		ParadasAlEntrar = F1->NumeroParadas;
		F1->EntradaNeumatico(F1->GetNeumatico() == ENeumaticoF1::Duro ? 1 : 2);
	}

	FVector Objetivo;
	float VelObjetivo;
	const float Mirada = FMath::Clamp(V * 0.5f, 1000.f, 3200.f);
	if (Fase == EFaseBoxes::PorCarril && Carril.Num() > 1)
	{
		// avanzar el indice del carril
		while (IndiceCarril < Carril.Num() - 1 && FVector::DistSquared2D(Carril[IndiceCarril + 1], Pos) < FVector::DistSquared2D(Carril[IndiceCarril], Pos))
		{
			++IndiceCarril;
		}
		Objetivo = PuntoAdelante(Carril, IndiceCarril, FMath::Min(Mirada, 1500.f), false);
		VelObjetivo = GM->LimiteBoxesKmh / 0.036f * 0.95f;
		if (F1 && F1->NumeroParadas > ParadasAlEntrar)
		{
			bParadaHecha = true;
		}
		if (bHayBox && !bParadaHecha)
		{
			// frenar hasta parar en el centro del box
			const FVector Hacia = PosicionBox - Pos;
			const float D = FVector::DotProduct(Hacia, Coche->GetActorForwardVector());
			if (D > -300.f)
			{
				VelObjetivo = FMath::Min(VelObjetivo, FMath::Sqrt(2.f * 550.f * FMath::Max(0.f, D - 100.f)));
			}
		}
		if (IndiceCarril >= Carril.Num() - 3)
		{
			Fase = EFaseBoxes::EnPista;
			Indice = GM->PuntoTrazadoCercano(Pos);
		}
	}
	else
	{
		int32 J = Indice;
		Objetivo = PuntoAdelante(T, Indice, Mirada, true, &J);
		// lateral: desvio propio + adelantamiento, sin salirse del asfalto
		const FVector Dir = (T[(J + 1) % N] - T[J]).GetSafeNormal2D();
		const FVector Derecha(-Dir.Y, Dir.X, 0.f);
		const float Max = FMath::Max(0.f, GM->GetMedioAnchoAsfalto() - 230.f);
		Objetivo += Derecha * FMath::Clamp(Desvio + DesvioEvasion, -Max, Max);
		VelObjetivo = VelT.IsValidIndex(Indice) ? VelT[(Indice + 1) % N] * Habilidad : 3000.f;
		// neumaticos gastados o pinchados: va mas despacio en curva
		if (F1)
		{
			VelObjetivo *= FMath::Sqrt(FMath::Clamp(F1->GetFactorAgarre(), 0.3f, 1.2f));
		}

		// fuera de pista mucho rato: vuelve al ultimo checkpoint
		const float Fuera = FVector::Dist2D(T[Indice], Pos);
		TiempoFuera = Fuera > GM->GetMedioAnchoAsfalto() + 1500.f ? TiempoFuera + DeltaSeconds : 0.f;
	}

	if (Coche->bCarreraTerminada)
	{
		VelObjetivo = FMath::Min(VelObjetivo, 2500.f);
	}
	VelObjetivo = EvitarTrafico(Coche, VelObjetivo, DeltaSeconds);
	Conducir(Coche, Objetivo, VelObjetivo, DeltaSeconds);

	// atascado contra algo
	const bool bParado = F1 && F1->IsEnParada();
	TiempoAtascado = (V < 250.f && !bParado && VelObjetivo > 600.f) ? TiempoAtascado + DeltaSeconds : 0.f;
	if (TiempoAtascado > 3.f || TiempoFuera > 3.f)
	{
		Coche->VolverAlCheckpoint();
		TiempoAtascado = 0.f;
		TiempoFuera = 0.f;
		Fase = EFaseBoxes::EnPista;
		Indice = -1;
	}
}

float AControladorBot::EvitarTrafico(ACarreraVehiculo* Coche, float VelObjetivo, float DeltaSeconds)
{
	const FTransform Yo = Coche->GetActorTransform();
	const float V = Coche->GetVelocity().Size2D();
	float Meta = 0.f;
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		if (*It == Coche)
		{
			continue;
		}
		const FVector L = Yo.InverseTransformPositionNoScale(It->GetActorLocation());
		const float Alcance = 1500.f + V * 0.6f;
		if (L.X < 0.f || L.X > Alcance || FMath::Abs(L.Y) > 330.f)
		{
			continue;
		}
		const float Su = FVector::DotProduct(It->GetVelocity(), Coche->GetActorForwardVector());
		if (Su < V - 150.f)
		{
			// mas lento delante: me abro hacia el lado contrario al que esta el
			Meta = L.Y >= 0.f ? -380.f : 380.f;
			if (L.X < 900.f && FMath::Abs(L.Y) < 230.f)
			{
				VelObjetivo = FMath::Min(VelObjetivo, Su * 0.97f);
			}
		}
	}
	DesvioEvasion = FMath::FInterpConstantTo(DesvioEvasion, Meta, DeltaSeconds, 260.f);
	return VelObjetivo;
}

void AControladorBot::Conducir(ACarreraVehiculo* Coche, const FVector& Objetivo, float VelObjetivo, float DeltaSeconds)
{
	const float V = Coche->GetVelocity().Size2D();
	const FVector L = Coche->GetActorTransform().InverseTransformPositionNoScale(Objetivo);
	const float Dist = FMath::Max(L.Size2D(), 100.f);
	const float Alfa = FMath::Atan2(L.Y, L.X);
	// pure pursuit: angulo de ruedas para pasar por el objetivo
	const float Delta = FMath::RadiansToDegrees(FMath::Atan(2.f * BatallaBot * FMath::Sin(Alfa) / Dist));
	const float MaxGrados = GiroMaximoBot * FactorGiro(V * 0.036f);
	Coche->EntradaDireccion(FMath::Clamp(Delta / MaxGrados, -1.f, 1.f));

	const float Diferencia = VelObjetivo - V;
	float Gas = 0.f;
	float Freno = 0.f;
	if (Diferencia > 150.f)
	{
		Gas = 1.f;
	}
	else if (Diferencia < -200.f)
	{
		Freno = FMath::Clamp(-Diferencia / 1000.f, 0.2f, 1.f);
	}
	else
	{
		Gas = FMath::Clamp(0.45f + Diferencia / 350.f, 0.f, 1.f);
	}
	// muy cruzado (despues de un trompo): sin gas a fondo
	if (FMath::Abs(Alfa) > FMath::DegreesToRadians(35.f))
	{
		Gas = FMath::Min(Gas, 0.5f);
	}
	// casi parado, el freno haria marcha atras
	if (V < 300.f)
	{
		Freno = 0.f;
		if (VelObjetivo < 50.f)
		{
			Gas = 0.f;
		}
	}
	Coche->EntradaAcelerar(Gas);
	Coche->EntradaFrenar(Freno);
}
