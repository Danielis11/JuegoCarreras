#include "Carrera/ControladorBot.h"
#include "Core/Medidor.h"
#include "Carrera/CarreraGameMode.h"
#include "Carrera/ZonaPits.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "Vehiculos/CocheF1.h"

#include "EngineUtils.h"
#include "Misc/CommandLine.h"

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
	Medidor::FTramo TramoMedidor(Medidor::Bots);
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

	if (!bHayBox && GM->GetCarrilBoxes().Num() > 1)
	{
		// su box propio (lo reparte el GameMode; los del mismo equipo quedan juntos)
		if (AZonaPits* Box = GM->GetBoxDe(Coche))
		{
			PosicionBox = Box->GetActorLocation();
			DireccionBox = Box->GetActorForwardVector().GetSafeNormal2D();
			bHayBox = true;
		}
	}

	Indice = GM->PuntoTrazadoCercano(Pos, Indice);
	// hacia donde gira la pista ~60 m mas adelante (para adelantar por dentro)
	if (Indice >= 0)
	{
		const FVector D0 = (T[(Indice + 1) % N] - T[Indice]).GetSafeNormal2D();
		const FVector D1 = (T[(Indice + 13) % N] - T[(Indice + 12) % N]).GetSafeNormal2D();
		const float Cruz = D0.X * D1.Y - D0.Y * D1.X;
		SignoCurva = FMath::Abs(Cruz) > 0.26f ? FMath::Sign(Cruz) : 0.f;
	}
	// desgaste real por vuelta (para la estrategia)
	if (F1)
	{
		if (!bEstrategiaLista)
		{
			bEstrategiaLista = true;
			UmbralDesgaste = FMath::FRandRange(0.72f, 0.84f);
			bPrefiereFullWet = FMath::FRand() < 0.4f;
			const float Km = GM->GetLongitudVuelta() / 100000.f;
			DesgastePorVuelta = ACocheF1::DesgasteBase(F1->GetNeumatico(), F1->EsPistaMojada()) * 1.25f * FMath::Max(Km, 1.f);
		}
		if (Coche->VueltaActual != VueltaMedida)
		{
			if (VueltaMedida > 0 && F1->NumeroParadas == ParadasMedida && F1->GetDesgaste() > DesgasteInicioVuelta)
			{
				DesgastePorVuelta = FMath::Lerp(DesgastePorVuelta, F1->GetDesgaste() - DesgasteInicioVuelta, 0.7f);
			}
			VueltaMedida = Coche->VueltaActual;
			ParadasMedida = F1->NumeroParadas;
			DesgasteInicioVuelta = F1->GetDesgaste();
		}
	}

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
		&& FVector::Dist2D(Pos, Carril[0]) < 2500.f
		&& FVector::DotProduct(Carril[1] - Carril[0], Coche->GetActorForwardVector()) > 0.f)
	{
		const int32 Compuesto = Coche->VueltaActual == VueltaEntradaBoxes ? -1 : DecidirParada(F1, GM);
		if (Compuesto >= 0)
		{
			Fase = EFaseBoxes::PorCarril;
			IndiceCarril = 0;
			bParadaHecha = false;
			ParadasAlEntrar = F1->NumeroParadas;
			VueltaEntradaBoxes = Coche->VueltaActual;
			F1->EntradaNeumatico(Compuesto);
			UE_LOG(LogTemp, Display, TEXT("BOT %s entra a boxes: vuelta %d desgaste %.2f (%.2f/vuelta, limite %.2f) pinchado=%d mojado=%d -> compuesto %d"),
				*Coche->NombrePiloto, Coche->VueltaActual, F1->GetDesgaste(), DesgastePorVuelta, UmbralDesgaste, int32(F1->IsPinchado()), int32(F1->EsPistaMojada()), Compuesto);
			if (AZonaPits* Box = GM->GetBoxDe(Coche))
			{
				PosicionBox = Box->GetActorLocation();
				DireccionBox = Box->GetActorForwardVector().GetSafeNormal2D();
				bHayBox = true;
			}
		}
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
			// su box: apuntar a la linea del box (puede estar a un lado del carril) y frenar hasta el centro
			const FVector Hacia = PosicionBox - Pos;
			const float D = FVector::DotProduct(Hacia, DireccionBox);
			if (D > -300.f)
			{
				VelObjetivo = FMath::Min(VelObjetivo, FMath::Sqrt(2.f * 550.f * FMath::Max(0.f, D - 100.f)));
			}
			static const bool bDepurar = FParse::Param(FCommandLine::Get(), TEXT("DepurarBoxesBots"));
			if (bDepurar && GetWorld()->GetTimeSeconds() >= ProximoLogBox)
			{
				ProximoLogBox = GetWorld()->GetTimeSeconds() + 0.5f;
				const float Lat = FVector::DotProduct(Hacia, FVector(-DireccionBox.Y, DireccionBox.X, 0.f));
				UE_LOG(LogTemp, Display, TEXT("BOXBOT %s D=%.0f lat=%.0f kmh=%.0f enZona=%d enParada=%d carril=%d/%d"), *Coche->NombrePiloto, D, Lat, V * 0.036f,
					F1 ? int32(F1->IsEnZonaBoxes()) : -1, F1 ? int32(F1->IsEnParada()) : -1, IndiceCarril, Carril.Num());
			}
			if (D > -300.f && D < 7000.f)
			{
				const float Mezcla = FMath::Clamp((7000.f - D) / 3000.f, 0.f, 1.f);
				const FVector EnBox = PosicionBox + DireccionBox * FMath::Max(450.f, D * 0.3f);
				Objetivo = FMath::Lerp(Objetivo, EnBox, Mezcla);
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
	// safety car: en fila detras del de delante; bandera amarilla: levantar el pie
	const float LimiteSC = GM->GetLimiteSafetyCarKmh(Coche);
	if (LimiteSC > 0.f)
	{
		VelObjetivo = FMath::Min(VelObjetivo, LimiteSC / 0.036f);
	}
	else if (GM->HayAmarilla(Coche))
	{
		VelObjetivo *= 0.85f;
	}
	if (Fase == EFaseBoxes::EnPista)
	{
		static const bool bIAAntigua = FParse::Param(FCommandLine::Get(), TEXT("IAAntigua"));
		VelObjetivo = bIAAntigua ? EvitarTraficoAntiguo(Coche, VelObjetivo, DeltaSeconds) : EvitarTrafico(Coche, VelObjetivo, DeltaSeconds);
	}
	else
	{
		// en el carril: sin adelantar, solo no chocar con el de delante
		DesvioEvasion = FMath::FInterpConstantTo(DesvioEvasion, 0.f, DeltaSeconds, 260.f);
		for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
		{
			if (*It == Coche) continue;
			const FVector L = Coche->GetActorTransform().InverseTransformPositionNoScale(It->GetActorLocation());
			if (L.X > 0.f && L.X < 1100.f && FMath::Abs(L.Y) < 240.f)
			{
				VelObjetivo = FMath::Min(VelObjetivo, FMath::Max(0.f, (L.X - 650.f) * 2.f));
			}
		}
	}
	Conducir(Coche, Objetivo, VelObjetivo, DeltaSeconds);

	// atascado contra algo
	const bool bParado = F1 && F1->IsEnParada();
	TiempoAtascado = (V < 250.f && !bParado && VelObjetivo > 600.f) ? TiempoAtascado + DeltaSeconds : 0.f;
	// enganchado a otro coche (ruedas trabadas) y lento: tambien se libera
	bool bPegado = false;
	if (V < 1700.f && !bParado && Fase == EFaseBoxes::EnPista)
	{
		for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It && !bPegado; ++It)
		{
			if (*It == Coche) { continue; }
			const FVector L = Coche->GetActorTransform().InverseTransformPositionNoScale(It->GetActorLocation());
			bPegado = FMath::Abs(L.X) < 520.f && FMath::Abs(L.Y) < 200.f && FMath::Abs(L.Z) < 150.f;
		}
	}
	TiempoEnredado = bPegado ? TiempoEnredado + DeltaSeconds : 0.f;
	if (TiempoEnredado > 4.f)
	{
		TiempoAtascado = 10.f;
		TiempoEnredado = 0.f;
	}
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
	// Todo se mide sobre el trazado (distancia a lo largo de la pista y lateral respecto a la linea central):
	// asi el coche de delante en plena curva sigue "delante" aunque no este en linea recta con el morro.
	ACarreraGameMode* GM = GetWorld()->GetAuthGameMode<ACarreraGameMode>();
	const TArray<FVector>& T = GM->GetTrazado();
	const TArray<float>& Dist = GM->GetDistanciasTrazado();
	const int32 N = T.Num();
	const float Largo = GM->GetLongitudVuelta();
	if (Indice < 0 || Dist.Num() != N || Largo <= 0.f)
	{
		return VelObjetivo;
	}
	auto Medir = [&](const FVector& P, int32 Idx, float& OutS, float& OutLat, FVector& OutDir)
	{
		OutDir = (T[(Idx + 1) % N] - T[Idx]).GetSafeNormal2D();
		const FVector Rel = P - T[Idx];
		OutS = Dist[Idx] + FVector::DotProduct(Rel, OutDir);
		OutLat = FVector::DotProduct(Rel, FVector(-OutDir.Y, OutDir.X, 0.f));
	};
	float MiS, MiLat;
	FVector MiDir;
	Medir(Coche->GetActorLocation(), Indice, MiS, MiLat, MiDir);
	const float V = FMath::Max(0.f, FVector::DotProduct(Coche->GetVelocity(), MiDir));
	// por donde voy a pasar: mi linea (desvio propio + evasion)
	const float MiLinea = Desvio + DesvioEvasion;
	const float Alcance = 2000.f + V * 0.9f;

	float MasCerca = TNumericLimits<float>::Max();
	float LatDelante = 0.f;
	float SuDelante = 0.f;
	bool bOcupado[2] = { false, false };   // 0 = derecha, 1 = izquierda
	float EmpujeLateral = 0.f;              // para separarse de un coche que va pegado al lado
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		ACarreraVehiculo* Otro = *It;
		if (Otro == Coche || FVector::DistSquared2D(Otro->GetActorLocation(), Coche->GetActorLocation()) > FMath::Square(Alcance + 1500.f))
		{
			continue;
		}
		// su punto del trazado: el que ya lleva su IA o uno buscado cerca del mio
		int32 SuIndice = -1;
		if (const AControladorBot* Bot = Cast<AControladorBot>(Otro->GetController()))
		{
			SuIndice = Bot->Indice;
		}
		if (SuIndice < 0)
		{
			SuIndice = GM->PuntoTrazadoCercano(Otro->GetActorLocation(), Indice);
		}
		float SuS, SuLat;
		FVector SuDir;
		Medir(Otro->GetActorLocation(), SuIndice, SuS, SuLat, SuDir);
		float Ds = SuS - MiS;
		if (Ds > Largo * 0.5f) { Ds -= Largo; }
		if (Ds < -Largo * 0.5f) { Ds += Largo; }
		const float DLat = SuLat - MiLat;

		// al lado (solapados o casi): ese lado esta ocupado
		if (Ds > -650.f && Ds < 650.f && FMath::Abs(DLat) < 520.f)
		{
			bOcupado[DLat > 0.f ? 0 : 1] = true;
			// demasiado pegado: separarse
			if (FMath::Abs(DLat) < 300.f)
			{
				EmpujeLateral += (DLat > 0.f ? -1.f : 1.f) * (300.f - FMath::Abs(DLat));
			}
		}
		// delante y en mi linea (ancho de un F1 ~200 cm, con margen)
		if (Ds > 200.f && Ds < Alcance && FMath::Min(FMath::Abs(SuLat - MiLinea), FMath::Abs(SuLat - MiLat)) < 260.f && Ds < MasCerca)
		{
			MasCerca = Ds;
			LatDelante = SuLat - MiLat;
			SuDelante = FVector::DotProduct(Otro->GetVelocity(), SuDir);
		}
	}

	float Meta = 0.f;
	TiempoLado = FMath::Max(0.f, TiempoLado - DeltaSeconds);
	if (MasCerca < Alcance)
	{
		// distancia de seguridad: no puede ir mas rapido de lo que le deja frenar a tiempo detras del otro
		const float Hueco = MasCerca - 520.f - V * 0.18f;
		const float Frenada = 1700.f;   // cm/s^2 de deceleracion "relativa" con margen
		const float VelSegura = FMath::Max(0.f, SuDelante) + FMath::Sqrt(2.f * Frenada * FMath::Max(Hueco, 0.f));
		VelObjetivo = FMath::Min(VelObjetivo, Hueco > 0.f ? VelSegura : FMath::Max(0.f, SuDelante * 0.9f));

		const bool bMasLento = SuDelante < V - 120.f || (SuDelante < VelObjetivo * 0.97f && MasCerca < 2200.f);
		if (bMasLento)
		{
			// elegir lado: por dentro de la curva que viene, o por donde no este el; nunca hacia un coche que va al lado
			if (TiempoLado <= 0.f || (LadoAdelanto != 0.f && bOcupado[LadoAdelanto > 0.f ? 0 : 1]))
			{
				float Lado = SignoCurva != 0.f ? SignoCurva : (LatDelante >= 0.f ? -1.f : 1.f);
				if (bOcupado[Lado > 0.f ? 0 : 1])
				{
					Lado = -Lado;
				}
				LadoAdelanto = bOcupado[Lado > 0.f ? 0 : 1] ? 0.f : Lado;
				TiempoLado = 2.5f;
			}
			Meta = LadoAdelanto * 430.f;
		}
		// rebufo en recta: un poco mas de punta detras de otro coche (solo con hueco de sobra)
		if (SignoCurva == 0.f && MasCerca > 1200.f && MasCerca < 2600.f && FMath::Abs(LatDelante) < 220.f && SuDelante > 2000.f && VelObjetivo > 5000.f)
		{
			VelObjetivo *= 1.035f;
		}
	}
	else if (TiempoLado <= 0.f)
	{
		LadoAdelanto = 0.f;
	}
	// nunca cerrar la puerta a un coche que va al lado: la evasion no se mueve hacia el lado ocupado
	if (bOcupado[0]) { Meta = FMath::Min(Meta, FMath::Max(DesvioEvasion, 0.f)); }
	if (bOcupado[1]) { Meta = FMath::Max(Meta, FMath::Min(DesvioEvasion, 0.f)); }
	if (EmpujeLateral != 0.f) { Meta += EmpujeLateral; }
	DesvioEvasion = FMath::FInterpConstantTo(DesvioEvasion, Meta, DeltaSeconds, 300.f);
	return VelObjetivo;
}

float AControladorBot::EvitarTraficoAntiguo(ACarreraVehiculo* Coche, float VelObjetivo, float DeltaSeconds)
{
	const FTransform Yo = Coche->GetActorTransform();
	const FVector Adelante = Coche->GetActorForwardVector();
	const float V = Coche->GetVelocity().Size2D();
	const float Alcance = 1500.f + V * 0.6f;
	float MasCerca = TNumericLimits<float>::Max();
	FVector LDelante = FVector::ZeroVector;
	float SuDelante = 0.f;
	bool bOcupado[2] = { false, false };
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		if (*It == Coche) { continue; }
		const FVector L = Yo.InverseTransformPositionNoScale(It->GetActorLocation());
		if (L.X > -700.f && L.X < 1400.f && FMath::Abs(L.Y) > 160.f && FMath::Abs(L.Y) < 750.f) { bOcupado[L.Y > 0.f ? 0 : 1] = true; }
		if (L.X < 0.f || L.X > Alcance || FMath::Abs(L.Y - DesvioEvasion * 0.3f) > 340.f) { continue; }
		if (L.X < MasCerca) { MasCerca = L.X; LDelante = L; SuDelante = FVector::DotProduct(It->GetVelocity(), Adelante); }
	}
	float Meta = 0.f;
	TiempoLado = FMath::Max(0.f, TiempoLado - DeltaSeconds);
	if (MasCerca < Alcance)
	{
		const bool bMasLento = SuDelante < V - 120.f || (SuDelante < VelObjetivo * 0.97f && MasCerca < 2200.f);
		if (bMasLento)
		{
			if (TiempoLado <= 0.f || (LadoAdelanto != 0.f && bOcupado[LadoAdelanto > 0.f ? 0 : 1]))
			{
				float Lado = SignoCurva != 0.f ? SignoCurva : (LDelante.Y >= 0.f ? -1.f : 1.f);
				if (bOcupado[Lado > 0.f ? 0 : 1]) { Lado = -Lado; }
				LadoAdelanto = bOcupado[Lado > 0.f ? 0 : 1] ? 0.f : Lado;
				TiempoLado = 2.5f;
			}
			Meta = LadoAdelanto * 430.f;
			if (MasCerca < 900.f && FMath::Abs(LDelante.Y) < 240.f) { VelObjetivo = FMath::Min(VelObjetivo, SuDelante * 0.97f); }
		}
		if (SignoCurva == 0.f && MasCerca < 2600.f && FMath::Abs(LDelante.Y) < 220.f && SuDelante > 2000.f && VelObjetivo > 5000.f) { VelObjetivo *= 1.035f; }
	}
	else if (TiempoLado <= 0.f) { LadoAdelanto = 0.f; }
	DesvioEvasion = FMath::FInterpConstantTo(DesvioEvasion, Meta, DeltaSeconds, 280.f);
	return VelObjetivo;
}

int32 AControladorBot::DecidirParada(ACocheF1* F1, ACarreraGameMode* GM)
{
	const bool bMojado = F1->EsPistaMojada();
	const ENeumaticoF1 Actual = F1->GetNeumatico();
	const bool bDeLluvia = Actual == ENeumaticoF1::Intermedio || Actual == ENeumaticoF1::Lluvia;
	// vueltas que quedan despues de esta (la entrada a boxes esta justo antes de meta)
	const int32 Restantes = FMath::Max(0, GM->NumeroVueltas - F1->VueltaActual);
	const float Desgaste = F1->GetDesgaste();
	const float PorVuelta = FMath::Max(DesgastePorVuelta, 0.01f);

	bool bParar = F1->IsPinchado();
	if (Restantes > 0)
	{
		// clima cambiado: slicks con lluvia o neumatico de lluvia con la pista seca
		bParar |= bMojado != bDeLluvia;
		// no llega a la siguiente vuelta sin pasarse de su limite... salvo que con lo que queda le baste
		const bool bNoLlega = Desgaste + PorVuelta > UmbralDesgaste;
		const bool bAguantaHastaElFinal = Desgaste + PorVuelta * Restantes <= 0.92f;
		bParar |= bNoLlega && !bAguantaHastaElFinal;
	}
	if (!bParar)
	{
		return -1;
	}
	if (bMojado)
	{
		return bPrefiereFullWet ? 4 : 3;
	}
	// seco: el compuesto mas rapido que aguante hasta el final (escalando el desgaste medido)
	const float BaseActual = FMath::Max(ACocheF1::DesgasteBase(Actual, false), 0.0001f);
	const int32 Vueltas = FMath::Max(Restantes, 1);
	for (int32 c = 0; c < 3; ++c)
	{
		const float Pred = PorVuelta * ACocheF1::DesgasteBase(static_cast<ENeumaticoF1>(c), false) / BaseActual;
		if (Pred * Vueltas <= 0.85f)
		{
			return c;
		}
	}
	return 2;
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
	else if (Diferencia < -160.f)
	{
		// freno progresivo (antes 0,2 -> 0 en fotogramas alternos: frenadas a tirones)
		Freno = FMath::Clamp((-Diferencia - 160.f) / 260.f, 0.08f, 1.f);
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
