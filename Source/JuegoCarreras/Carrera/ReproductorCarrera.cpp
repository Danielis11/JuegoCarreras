#include "Carrera/ReproductorCarrera.h"
#include "Carrera/CarreraGameMode.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "ChaosVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	constexpr float Frecuencia = 20.f;       // muestras por segundo
	constexpr float Memoria = 100.f;         // segundos que se guardan
	constexpr float Duracion = 60.f;         // segundos que dura la repeticion
}

AReproductorCarrera::AReproductorCarrera()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetActorTickEnabled(true);
}

// ---------------------------------------------------------------- grabacion

void AReproductorCarrera::Grabar()
{
	const float Ahora = GetWorld()->GetTimeSeconds();
	if (Ahora < ProximaMuestra)
	{
		return;
	}
	ProximaMuestra = Ahora + 1.f / Frecuencia;
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		FPistaCoche* Pista = Pistas.FindByPredicate([&](const FPistaCoche& P) { return P.Coche.Get() == *It; });
		if (!Pista)
		{
			Pista = &Pistas.AddDefaulted_GetRef();
			Pista->Coche = *It;
		}
		FMuestraRepeticion M;
		M.T = Ahora;
		M.Pos = It->GetActorLocation();
		M.Rot = It->GetActorQuat();
		M.Kmh = It->GetVelocidadKmh();
		Pista->Muestras.Add(M);
		// solo se guarda lo ultimo
		if (Pista->Muestras.Num() > (Memoria + 5.f) * Frecuencia)
		{
			Pista->Muestras.RemoveAt(0, FMath::RoundToInt(5.f * Frecuencia), false);
		}
	}
	// para encuadrar el final: cuando el coche del jugador cruza la meta
	if (FinFoco < 0.f)
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (const ACarreraVehiculo* V = Cast<ACarreraVehiculo>(PC->GetPawn()))
			{
				if (V->bCarreraTerminada)
				{
					FinFoco = Ahora;
				}
			}
		}
	}
}

bool AReproductorCarrera::Muestrear(const FPistaCoche& Pista, float T, FMuestraRepeticion& Out) const
{
	const TArray<FMuestraRepeticion>& S = Pista.Muestras;
	if (S.Num() == 0)
	{
		return false;
	}
	if (T <= S[0].T) { Out = S[0]; return true; }
	if (T >= S.Last().T) { Out = S.Last(); return true; }
	int32 Lo = 0, Hi = S.Num() - 1;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		(S[Mid].T <= T ? Lo : Hi) = Mid;
	}
	const FMuestraRepeticion& A = S[Lo];
	const FMuestraRepeticion& B = S[Hi];
	const float Alfa = (T - A.T) / FMath::Max(B.T - A.T, 1e-4f);
	Out.T = T;
	Out.Pos = FMath::Lerp(A.Pos, B.Pos, Alfa);
	Out.Rot = FQuat::Slerp(A.Rot, B.Rot, Alfa);
	Out.Kmh = FMath::Lerp(A.Kmh, B.Kmh, Alfa);
	return true;
}

// ---------------------------------------------------------------- reproduccion

void AReproductorCarrera::Congelar()
{
	for (FPistaCoche& P : Pistas)
	{
		ACarreraVehiculo* C = P.Coche.Get();
		if (!C)
		{
			continue;
		}
		C->bEnRepeticion = true;
		if (USkeletalMeshComponent* Malla = C->GetMesh())
		{
			Malla->SetSimulatePhysics(false);
			// sin colision: ni choques ni puntos de control mientras los coches "teletransportan"
			Malla->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		if (UChaosVehicleMovementComponent* Mov = C->GetVehicleMovementComponent())
		{
			Mov->SetComponentTickEnabled(false);
		}
		if (AController* IA = C->GetController(); IA && !IA->IsPlayerController())
		{
			IA->SetActorTickEnabled(false);   // los bots no deben "desatascar" coches congelados
		}
	}
}

void AReproductorCarrera::Empezar(ACarreraVehiculo* Foco)
{
	if (bReproduciendo)
	{
		return;
	}
	Pistas.RemoveAll([](const FPistaCoche& P) { return !P.Coche.IsValid() || P.Muestras.Num() < 2; });
	if (Pistas.Num() == 0)
	{
		return;
	}
	float Ultimo = 0.f, Primero = TNumericLimits<float>::Max();
	for (const FPistaCoche& P : Pistas)
	{
		Ultimo = FMath::Max(Ultimo, P.Muestras.Last().T);
		Primero = FMath::Min(Primero, P.Muestras[0].T);
	}
	// el final de la carrera del jugador (y unos segundos de la vuelta de enfriamiento)
	Fin = FinFoco > 0.f ? FMath::Min(Ultimo, FinFoco + 5.f) : Ultimo;
	Inicio = FMath::Max(Primero, Fin - Duracion);
	Tiempo = Inicio;
	IndiceFoco = FMath::Max(0, Pistas.IndexOfByPredicate([&](const FPistaCoche& P) { return P.Coche.Get() == Foco; }));

	Congelar();
	PrepararCamarasTV();
	if (!Camara)
	{
		Camara = GetWorld()->SpawnActor<ACameraActor>();
		Camara->GetCameraComponent()->bConstrainAspectRatio = false;
		Camara->GetCameraComponent()->PostProcessBlendWeight = 1.f;
		Camara->GetCameraComponent()->PostProcessSettings.bOverride_MotionBlurAmount = true;
		Camara->GetCameraComponent()->PostProcessSettings.MotionBlurAmount = 0.35f;
	}
	bReproduciendo = true;
	PasoGuion = 0;
	CamaraTV = -1;
	FMuestraRepeticion M;
	Muestrear(Pistas[IndiceFoco], Tiempo, M);
	SiguientePlano(M);
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		PC->SetViewTarget(Camara);
	}
}

void AReproductorCarrera::Terminar()
{
	if (!bReproduciendo)
	{
		return;
	}
	bReproduciendo = false;
	// los coches se quedan donde acaba la grabacion (la carrera ya ha terminado), en silencio
	for (FPistaCoche& P : Pistas)
	{
		if (ACarreraVehiculo* C = P.Coche.Get())
		{
			C->KmhRepeticion = 0.f;
		}
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->GetPawn())
		{
			PC->SetViewTarget(PC->GetPawn());
		}
	}
}

void AReproductorCarrera::CambiarFoco(int32 Delta)
{
	if (Pistas.Num() > 0)
	{
		IndiceFoco = (IndiceFoco + Delta + Pistas.Num()) % Pistas.Num();
		CamaraTV = -1;
		PasoGuion = 0;
		FMuestraRepeticion M;
		if (Muestrear(Pistas[IndiceFoco], Tiempo, M))
		{
			SiguientePlano(M);
		}
	}
}

ACarreraVehiculo* AReproductorCarrera::GetFoco() const
{
	return Pistas.IsValidIndex(IndiceFoco) ? Pistas[IndiceFoco].Coche.Get() : nullptr;
}

float AReproductorCarrera::GetProgreso() const
{
	return Fin > Inicio ? FMath::Clamp((Tiempo - Inicio) / (Fin - Inicio), 0.f, 1.f) : 0.f;
}

FString AReproductorCarrera::GetNombrePlano() const
{
	switch (Plano)
	{
	case EPlano::Helicoptero: return TEXT("HELICÓPTERO");
	case EPlano::ABordo:      return TEXT("CÁMARA A BORDO");
	case EPlano::Lateral:     return TEXT("TRAVELLING");
	default:                  return FString::Printf(TEXT("CÁMARA %d"), CamaraTV + 1);
	}
}

void AReproductorCarrera::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bReproduciendo)
	{
		Grabar();
		return;
	}
	Tiempo += DeltaSeconds;
	if (Tiempo > Fin)
	{
		// en bucle, como en la tele mientras se ven los resultados
		Tiempo = Inicio;
		PasoGuion = 0;
		CamaraTV = -1;
	}
	for (FPistaCoche& P : Pistas)
	{
		ACarreraVehiculo* C = P.Coche.Get();
		FMuestraRepeticion M;
		if (C && Muestrear(P, Tiempo, M))
		{
			C->SetActorLocationAndRotation(M.Pos, M.Rot, false, nullptr, ETeleportType::TeleportPhysics);
			C->KmhRepeticion = M.Kmh;
		}
	}
	FMuestraRepeticion Foco;
	if (Pistas.IsValidIndex(IndiceFoco) && Muestrear(Pistas[IndiceFoco], Tiempo, Foco))
	{
		MoverCamara(Foco, DeltaSeconds);
	}
}

// ---------------------------------------------------------------- realizacion

void AReproductorCarrera::PrepararCamarasTV()
{
	if (CamarasTV.Num() > 0)
	{
		return;
	}
	const ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	if (!GM)
	{
		return;
	}
	const TArray<FVector>& Tr = GM->GetTrazado();
	const TArray<float>& Dist = GM->GetDistanciasTrazado();
	const int32 N = Tr.Num();
	if (N < 30 || Dist.Num() != N)
	{
		return;
	}
	float Siguiente = 0.f;
	int32 Lado = 1;
	for (int32 i = 0; i < N; ++i)
	{
		if (Dist[i] < Siguiente)
		{
			continue;
		}
		Siguiente = Dist[i] + 17000.f;   // una camara cada ~170 m
		const FVector T = (Tr[(i + 4) % N] - Tr[(i - 4 + N) % N]).GetSafeNormal2D();
		const FVector Normal(-T.Y, T.X, 0.f);
		// por fuera de la curva que viene (mejor vista del coche entrando); en recta, alternando lados
		const float Giro = FVector::CrossProduct(T, Tr[(i + 25) % N] - Tr[i]).Z;
		const float Signo = FMath::Abs(Giro) > 1e5f ? -FMath::Sign(Giro) : (Lado = -Lado);
		FVector Pos = Tr[i] + Normal * Signo * 2800.f;
		// a la altura del suelo de ese punto + una grua de 7 m
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(CamaraTV), false);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Pos + FVector(0.f, 0.f, 5000.f), Pos - FVector(0.f, 0.f, 5000.f), ECC_Visibility, Q))
		{
			Pos.Z = Hit.ImpactPoint.Z;
		}
		Pos.Z = FMath::Max(Pos.Z, Tr[i].Z) + 700.f;
		CamarasTV.Add(Pos);
		IndiceTrazadoTV.Add(i);
	}
}

bool AReproductorCarrera::Tapada(const FVector& Desde, const FVector& Hasta) const
{
	FHitResult Hit;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(PlanoTV), false);
	return GetWorld()->LineTraceSingleByChannel(Hit, Desde, Hasta, ECC_Visibility, Q) && Hit.Distance < FVector::Dist(Desde, Hasta) - 400.f;
}

int32 AReproductorCarrera::ElegirCamaraTV(const FVector& Pos) const
{
	const ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	if (!GM || CamarasTV.Num() == 0)
	{
		return -1;
	}
	const TArray<float>& Dist = GM->GetDistanciasTrazado();
	const float Total = Dist.Last();
	const float Aqui = Dist[GM->PuntoTrazadoCercano(Pos)];
	// la camara que esta un poco por delante del coche (lo ve llegar y pasar) y que no tenga nada delante
	int32 Mejor = -1;
	float MejorDelante = TNumericLimits<float>::Max();
	for (int32 k = 0; k < CamarasTV.Num(); ++k)
	{
		float Delante = Dist[IndiceTrazadoTV[k]] - Aqui;
		if (Delante < 0.f) { Delante += Total; }
		if (Delante < 3000.f || Delante > 26000.f || Delante >= MejorDelante || k == CamaraTV)
		{
			continue;
		}
		if (Tapada(CamarasTV[k], Pos + FVector(0.f, 0.f, 80.f)))
		{
			continue;
		}
		Mejor = k;
		MejorDelante = Delante;
	}
	return Mejor;
}

void AReproductorCarrera::SiguientePlano(const FMuestraRepeticion& M)
{
	// guion del realizador: sobre todo camaras de pista, salpicadas de otros planos
	static const EPlano Guion[] = { EPlano::Television, EPlano::Television, EPlano::Helicoptero, EPlano::Television,
		EPlano::ABordo, EPlano::Television, EPlano::Television, EPlano::Lateral };
	Plano = Guion[PasoGuion % UE_ARRAY_COUNT(Guion)];
	++PasoGuion;
	if (Plano == EPlano::Television)
	{
		const int32 K = ElegirCamaraTV(M.Pos);
		if (K < 0)
		{
			Plano = EPlano::Helicoptero;
		}
		else
		{
			CamaraTV = K;
		}
	}
	TiempoPlano = 0.f;
	// los planos que siguen al coche empiezan ya colocados (corte seco, como en la tele)
	const FVector F = M.Rot.GetForwardVector();
	const FVector R = M.Rot.GetRightVector();
	switch (Plano)
	{
	case EPlano::Television: PosSuave = CamarasTV[CamaraTV]; break;
	case EPlano::Helicoptero: PosSuave = M.Pos - F * 2600.f + R * 900.f + FVector(0.f, 0.f, 1800.f); break;
	case EPlano::Lateral: PosSuave = M.Pos + R * 650.f - F * 150.f + FVector(0.f, 0.f, 70.f); break;
	default: break;
	}
	RotSuave = (M.Pos - PosSuave).Rotation();
	FOVSuave = Plano == EPlano::Television ? FMath::Clamp(2.f * FMath::RadiansToDegrees(FMath::Atan(800.f / FMath::Max(1.f, FVector::Dist(PosSuave, M.Pos)))), 7.f, 55.f) : 45.f;
}

void AReproductorCarrera::MoverCamara(const FMuestraRepeticion& M, float Dt)
{
	TiempoPlano += Dt;
	const FVector F = M.Rot.GetForwardVector();
	const FVector R = M.Rot.GetRightVector();
	const FVector Objetivo = M.Pos + FVector(0.f, 0.f, 50.f);
	FVector Pos = PosSuave;
	FRotator Rot;
	float FOV = 45.f;
	bool bCambiar = false;
	switch (Plano)
	{
	case EPlano::Television:
	{
		Pos = CamarasTV[CamaraTV];
		const float D = FVector::Dist(Pos, Objetivo);
		// operador de camara: sigue al coche con un poco de retraso y hace zoom para que ocupe lo mismo en pantalla
		// apunta un poco por delante (el operador anticipa) para que el coche no se salga del encuadre
		const FVector Anticipo = F * (M.Kmh / 0.036f) * 0.12f;
		RotSuave = FMath::RInterpTo(RotSuave, (Objetivo + Anticipo - Pos).Rotation(), Dt, 14.f);
		Rot = RotSuave;
		FOV = FMath::Clamp(2.f * FMath::RadiansToDegrees(FMath::Atan(800.f / FMath::Max(D, 1.f))), 7.f, 55.f);
		FOVSuave = FMath::FInterpTo(FOVSuave, FOV, Dt, 4.f);
		FOV = FOVSuave;
		// el coche ya ha pasado y se aleja, o se ha ido muy lejos
		const bool bPasado = FVector::DotProduct(Objetivo - Pos, F) > 0.f && D > 4500.f;
		bCambiar = bPasado || D > 30000.f || TiempoPlano > 10.f;
		if (!bCambiar && GetWorld()->GetTimeSeconds() > ProximaComprobacion)
		{
			ProximaComprobacion = GetWorld()->GetTimeSeconds() + 0.3f;
			bCambiar = TiempoPlano > 1.f && Tapada(Pos, Objetivo + FVector(0.f, 0.f, 40.f));
		}
		break;
	}
	case EPlano::Helicoptero:
	{
		const FVector Deseada = M.Pos - F * 2600.f + R * 900.f + FVector(0.f, 0.f, 1800.f);
		PosSuave = FMath::VInterpTo(PosSuave, Deseada, Dt, 2.5f);
		Pos = PosSuave;
		Rot = (Objetivo - Pos).Rotation();
		FOV = 42.f;
		bCambiar = TiempoPlano > 5.5f;
		break;
	}
	case EPlano::ABordo:
	{
		// encima de la toma de aire, mirando por delante del halo
		Pos = M.Pos + M.Rot.RotateVector(FVector(-70.f, 0.f, 128.f));
		Rot = (M.Rot * FQuat(FRotator(-5.f, 0.f, 0.f))).Rotator();
		FOV = 88.f;
		bCambiar = TiempoPlano > 4.5f;
		break;
	}
	case EPlano::Lateral:
	{
		const FVector Deseada = M.Pos + R * 650.f - F * 150.f + FVector(0.f, 0.f, 70.f);
		PosSuave = FMath::VInterpTo(PosSuave, Deseada, Dt, 6.f);
		Pos = PosSuave;
		Rot = (Objetivo - Pos).Rotation();
		FOV = 50.f;
		bCambiar = TiempoPlano > 4.f;
		break;
	}
	}
	Camara->SetActorLocationAndRotation(Pos, Rot);
	Camara->GetCameraComponent()->SetFieldOfView(FOV);
	if (bCambiar)
	{
		SiguientePlano(M);
	}
}
