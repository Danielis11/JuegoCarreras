#include "Carrera/CarreraGameMode.h"
#include "Carrera/CarreraCheckpoint.h"
#include "Carrera/CarreraPlayerController.h"
#include "Carrera/ZonaPits.h"
#include "Carrera/ControladorBot.h"
#include "Carrera/SenalPista.h"
#include "Pistas/TrazadoPista.h"
#include "Pistas/LucesPista.h"
#include "Vehiculos/CocheF1.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "Vehiculos/CocheDeportivo.h"
#include "GameFramework/PlayerStart.h"
#include "Core/CarreraGameInstance.h"
#include "JuegoCarreras.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "EngineUtils.h"
#include "Algo/Reverse.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/CommandLine.h"
#include "ChaosVehicleMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/BoxComponent.h"

ACarreraGameMode::ACarreraGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	PlayerControllerClass = ACarreraPlayerController::StaticClass();

	// Si existe BP_Coche se usa; si no, el coche deportivo en C++.
	static ConstructorHelpers::FClassFinder<APawn> CocheBP(TEXT("/Game/JuegoCarreras/Blueprints/BP_Coche"));
	DefaultPawnClass = CocheBP.Succeeded() ? CocheBP.Class : TSubclassOf<APawn>(ACocheDeportivo::StaticClass());
}

int32 ACarreraGameMode::IndiceJugador(const AController* Controlador)
{
	const APlayerController* PC = Cast<APlayerController>(Controlador);
	return (PC && PC->GetLocalPlayer()) ? PC->GetLocalPlayer()->GetLocalPlayerIndex() : 0;
}

UClass* ACarreraGameMode::GetDefaultPawnClassForController_Implementation(AController* InController)
{
	if (const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		// Pruebas: -Coche="F1 Audi" elige el coche por nombre sin pasar por el menu
		FString Pedido;
		if (FParse::Value(FCommandLine::Get(), TEXT("Coche="), Pedido))
		{
			for (const FInfoCoche& C : GI->Coches)
			{
				if (C.Clase && C.Nombre.ToString().Contains(Pedido))
				{
					return C.Clase;
				}
			}
		}
		const FInfoCoche Info = GI->GetCocheJugador(IndiceJugador(InController));
		if (Info.Clase)  // el juego es solo de F1: sin menu tambien sale el monoplaza del catalogo
		{
			return Info.Clase;
		}
	}
	return Super::GetDefaultPawnClassForController_Implementation(InController);
}

APawn* ACarreraGameMode::SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot)
{
	// Parrilla: los jugadores salen a mitad de parrilla, los bots ocupan el resto de casillas
	const int32 Jugador = IndiceJugador(NewPlayer);
	if (StartSpot)
	{
		SalidaParrilla = StartSpot->GetActorTransform();
	}
	FTransform Salida = CasillaParrilla(CasillaJugador(Jugador));
	APawn* Pawn = SpawnDefaultPawnAtTransform(NewPlayer, Salida);

	if (ACarreraVehiculo* Vehiculo = Cast<ACarreraVehiculo>(Pawn))
	{
		const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
		if (GI && GI->bVieneDelMenu)
		{
			const FInfoCoche Info = GI->GetCocheJugador(Jugador);
			if (UMaterialInterface* Pintura = Info.Pintura.LoadSynchronous())
			{
				Vehiculo->AplicarPintura(Pintura);
			}
			if (UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(Vehiculo->GetVehicleMovementComponent()))
			{
				Mov->SetMaxEngineTorque(Mov->EngineSetup.MaxTorque * Info.MultiplicadorPotencia);
			}
		}

		if (bUsarCuentaAtras && !bSalidaDada)
		{
			Vehiculo->SetPuedeConducir(false);
		}
	}
	return Pawn;
}

float ACarreraGameMode::GetSegundosParaSalida() const
{
	if (!bUsarCuentaAtras || bSalidaDada || !GetWorld())
	{
		return 0.f;
	}
	return FMath::Max(0.f, InicioCuentaAtras + DuracionCuentaAtras - GetWorld()->GetTimeSeconds());
}

float ACarreraGameMode::GetSegundosDesdeSalida() const
{
	return (bSalidaDada && GetWorld()) ? GetWorld()->GetTimeSeconds() - TiempoSalida : -1.f;
}

int32 ACarreraGameMode::CasillaJugador(int32 Jugador) const
{
	const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
	const int32 Bots = GI ? GI->GetNumeroBots() : 0;
	return Bots / 2 + Jugador;
}

FTransform ACarreraGameMode::CasillaParrilla(int32 Casilla) const
{
	FTransform Base = SalidaParrilla;
	if (Base.Equals(FTransform::Identity))
	{
		for (TActorIterator<APlayerStart> It(GetWorld()); It; ++It)
		{
			Base = It->GetActorTransform();
			break;
		}
	}
	Base.SetScale3D(FVector::OneVector);
	const FRotator Rumbo(0.f, Base.Rotator().Yaw, 0.f);
	const FVector Lado = FRotationMatrix(Rumbo).GetUnitAxis(EAxis::Y);
	const FVector Frente = FRotationMatrix(Rumbo).GetUnitAxis(EAxis::X);
	Base.SetRotation(Rumbo.Quaternion());
	Base.SetLocation(Base.GetLocation() + Lado * (Casilla % 2 == 0 ? -240.f : 240.f) - Frente * (800.f * Casilla));
	return Base;
}

void ACarreraGameMode::CrearBots()
{
	const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
	const int32 Bots = GI ? GI->GetNumeroBots() : 0;
	if (Bots <= 0 || !GI || Trazado.Num() < 10)
	{
		return;
	}
	TArray<int32> Ocupadas;
	for (int32 j = 0; j < GI->GetNumeroJugadores(); ++j)
	{
		Ocupadas.Add(CasillaJugador(j));
	}
	TArray<FInfoCoche> F1s;
	for (const FInfoCoche& C : GI->Coches)
	{
		if (C.Clase && C.Clase->IsChildOf(ACocheF1::StaticClass()))
		{
			F1s.Add(C);
		}
	}
	if (F1s.Num() == 0)
	{
		return;
	}
	int32 Casilla = 0;
	for (int32 b = 0; b < Bots; ++b)
	{
		while (Ocupadas.Contains(Casilla))
		{
			++Casilla;
		}
		const FInfoCoche& Info = F1s[(b + 1) % F1s.Num()];
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FTransform T = CasillaParrilla(Casilla++);
		T.AddToTranslation(FVector(0.f, 0.f, 30.f));
		ACarreraVehiculo* Coche = GetWorld()->SpawnActor<ACarreraVehiculo>(Info.Clase, T, P);
		if (!Coche)
		{
			continue;
		}
		Coche->ConfigurarComoBot();
		{
			// pilotos inventados para la torre de posiciones
			static const TCHAR* Nombres[] = { TEXT("VAL"), TEXT("NOR"), TEXT("MRC"), TEXT("OKA"), TEXT("DUV"), TEXT("HRT"), TEXT("ARJ"), TEXT("KOW"), TEXT("FER") };
			static const int32 Dorsales[] = { 8, 12, 19, 21, 29, 36, 47, 58, 72 };
			Coche->NombrePiloto = Nombres[b % UE_ARRAY_COUNT(Nombres)];
			Coche->Dorsal = Dorsales[b % UE_ARRAY_COUNT(Dorsales)];
		}
		AControladorBot* Bot = GetWorld()->SpawnActor<AControladorBot>(AControladorBot::StaticClass(), T, P);
		if (Bot)
		{
			// los de delante algo mas rapidos; nadie es perfecto
			Bot->Habilidad = FMath::Clamp(0.97f - 0.012f * b + FMath::FRandRange(-0.015f, 0.015f), 0.86f, 0.985f);
			Bot->Desvio = FMath::FRandRange(-120.f, 120.f);
			Bot->Possess(Coche);
		}
		if (UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(Coche->GetVehicleMovementComponent()))
		{
			Mov->SetMaxEngineTorque(Mov->EngineSetup.MaxTorque * Info.MultiplicadorPotencia);
		}
		if (bUsarCuentaAtras && !bSalidaDada)
		{
			Coche->SetPuedeConducir(false);
		}
		++NumeroBotsCarrera;
	}
	UE_LOG(LogCarreras, Display, TEXT("MEDIR bots creados: %d"), NumeroBotsCarrera);
}

void ACarreraGameMode::CalcularVelocidades()
{
	const int32 N = Trazado.Num();
	VelocidadTrazado.Init(9000.f, N);
	if (N < 10)
	{
		return;
	}
	const float Lateral = BotsAgarreG * 980.f;
	for (int32 i = 0; i < N; ++i)
	{
		const FVector A = Trazado[(i - 3 + N) % N];
		const FVector B = Trazado[i];
		const FVector C = Trazado[(i + 3) % N];
		const float ab = FVector::Dist2D(A, B), bc = FVector::Dist2D(B, C), ca = FVector::Dist2D(C, A);
		const float Area2 = FMath::Abs((B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X));
		const float Radio = Area2 > 1.f ? ab * bc * ca / (2.f * Area2) : 1e7f;
		VelocidadTrazado[i] = FMath::Min(9200.f, FMath::Sqrt(Lateral * Radio));
	}
	// la curva manda: la mas lenta de los vecinos
	TArray<float> Copia = VelocidadTrazado;
	for (int32 i = 0; i < N; ++i)
	{
		for (int32 k = -2; k <= 2; ++k)
		{
			VelocidadTrazado[i] = FMath::Min(VelocidadTrazado[i], Copia[(i + k + N) % N]);
		}
	}
	// frenada: hacia atras, la velocidad desde la que se llega a tiempo a la siguiente
	const float Frenada = BotsFrenadaG * 980.f;
	for (int32 Pasada = 0; Pasada < 2; ++Pasada)
	{
		for (int32 i = N - 1; i >= 0; --i)
		{
			const int32 j = (i + 1) % N;
			const float ds = FVector::Dist2D(Trazado[i], Trazado[j]);
			VelocidadTrazado[i] = FMath::Min(VelocidadTrazado[i], FMath::Sqrt(FMath::Square(VelocidadTrazado[j]) + 2.f * Frenada * ds));
		}
	}
}

int32 ACarreraGameMode::PuntoTrazadoCercano(const FVector& X, int32 Pista) const
{
	const int32 N = Trazado.Num();
	if (N == 0)
	{
		return 0;
	}
	int32 Mejor = 0;
	float MejorD = TNumericLimits<float>::Max();
	const int32 Desde = Pista >= 0 ? Pista - 10 : 0;
	const int32 Hasta = Pista >= 0 ? Pista + 30 : N - 1;
	for (int32 k = Desde; k <= Hasta; ++k)
	{
		const int32 i = (k % N + N) % N;
		const float D = FVector::DistSquared2D(Trazado[i], X);
		if (D < MejorD) { MejorD = D; Mejor = i; }
	}
	// si se ha ido lejos (reaparicion), busqueda completa
	if (Pista >= 0 && MejorD > FMath::Square(4000.f))
	{
		return PuntoTrazadoCercano(X, -1);
	}
	return Mejor;
}

bool ACarreraGameMode::EstaEnCarrilBoxes(const FVector& X) const
{
	if (CarrilBoxes.Num() < 2 || !CajaCarrilBoxes.IsInsideXY(X))
	{
		return false;
	}
	float MinCarril = TNumericLimits<float>::Max();
	for (const FVector& P : CarrilBoxes)
	{
		MinCarril = FMath::Min(MinCarril, (float)FVector::DistSquared2D(P, X));
	}
	if (MinCarril > FMath::Square(650.f))
	{
		return false;
	}
	// mas cerca del carril que de la pista (en la entrada y la salida comparten asfalto)
	const int32 i = PuntoTrazadoCercano(X);
	return Trazado.IsValidIndex(i) && FVector::DistSquared2D(Trazado[i], X) > MinCarril && FVector::Dist2D(Trazado[i], X) > MedioAnchoAsfalto + 150.f;
}

void ACarreraGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Pruebas de rendimiento: -MedirFPS escribe FPS y tiempos en el log cada 2 s; -SalirTras=40 cierra el juego
	static const bool bMedir = FParse::Param(FCommandLine::Get(), TEXT("MedirFPS"));
	if (bMedir)
	{
		static int32 Frames = 0;
		static double Inicio = FPlatformTime::Seconds();
		static double PeorFrame = 0.0;
		++Frames;
		PeorFrame = FMath::Max(PeorFrame, (double)DeltaSeconds);
		const double Ahora = FPlatformTime::Seconds();
		if (Ahora - Inicio >= 2.0)
		{
			FString Coche = TEXT("sin coche");
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (APawn* P = PC->GetPawn())
				{
					Coche = FString::Printf(TEXT("%s pos=%s vel=%.0fkmh"), *P->GetClass()->GetName(), *P->GetActorLocation().ToCompactString(), P->GetVelocity().Size() * 0.036f);
					if (ACarreraVehiculo* VM = Cast<ACarreraVehiculo>(P))
					{
						// altura de la parte baja de la caja de fisica sobre el suelo y cabeceo
						float Hueco = -1.f;
						for (FBodyInstance* Cuerpo : VM->GetMesh()->Bodies)
						{
							if (!Cuerpo) { continue; }
							const FBox Caja = Cuerpo->GetBodyBounds();
							FHitResult Suelo;
							FCollisionQueryParams Q; Q.AddIgnoredActor(VM);
							if (GetWorld()->LineTraceSingleByChannel(Suelo, Caja.GetCenter(), Caja.GetCenter() - FVector(0, 0, 2000), ECC_WorldStatic, Q))
							{
								Hueco = Caja.Min.Z - Suelo.ImpactPoint.Z;
							}
						}
						if (UChaosWheeledVehicleMovementComponent* MW = Cast<UChaosWheeledVehicleMovementComponent>(VM->GetVehicleMovementComponent()))
						{
							for (int32 r = 0; r < MW->GetNumWheels(); ++r)
							{
								const FWheelStatus& E = MW->GetWheelState(r);
								const UChaosVehicleWheel* RU = MW->Wheels.IsValidIndex(r) ? MW->Wheels[r] : nullptr;
								Coche += FString::Printf(TEXT(" r%d[%s c=%d susp=%.2f off=%s]"), r, RU ? *MW->WheelSetups[r].BoneName.ToString().Right(5) : TEXT("?"),
									E.bInContact ? 1 : 0, E.NormalizedSuspensionLength, RU ? *VM->GetMesh()->GetSocketLocation(MW->WheelSetups[r].BoneName).ToCompactString() : TEXT(""));
							}
						}
						if (const ACocheF1* F1 = Cast<ACocheF1>(VM)) { Coche += FString::Printf(TEXT(" DERIVA=%.1f"), F1->GetAnguloDeriva()); }
						{
							float DC = 0.f, AC = 0.f; int32 SC = 0;
							Coche += GetProximaCurva(VM, DC, SC, AC) ? FString::Printf(TEXT(" CURVA=%.0fm,%s,%.0fgr"), DC / 100.f, SC > 0 ? TEXT("der") : TEXT("izq"), AC) : FString(TEXT(" CURVA=no"));
						}
						Coche += FString::Printf(TEXT(" giro=%s cuerpo=%s hueco=%.0fcm marcha=%d rpm=%.0f"), *VM->GetActorRotation().ToCompactString(), *(VM->GetMesh()->GetBodyInstance() ? VM->GetMesh()->GetBodyInstance()->GetUnrealWorldTransform().Rotator().ToCompactString() : FString()), Hueco,
							VM->GetVehicleMovementComponent()->GetCurrentGear(), Cast<UChaosWheeledVehicleMovementComponent>(VM->GetVehicleMovementComponent()) ? Cast<UChaosWheeledVehicleMovementComponent>(VM->GetVehicleMovementComponent())->GetEngineRotationSpeed() : 0.f);
					}
				}
			}
			UE_LOG(LogCarreras, Display, TEXT("MEDIR fps=%.1f peor=%.0fms juego=%.1fms render=%.1fms gpu=%.1fms | %s"),
				Frames / (Ahora - Inicio), PeorFrame * 1000.0, FPlatformTime::ToMilliseconds(GGameThreadTime),
				FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), *Coche);
			// clasificacion: posicion, coche, velocidad, vuelta y si es bot
			FString Tabla;
			for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
			{
				if (It->GetController())
				{
					const ACocheF1* F = Cast<ACocheF1>(*It);
					Tabla += FString::Printf(TEXT(" [P%d %s%s %.0fkmh v%d cp%d%s%s]"), GetPosicion(*It), It->EsBot() ? TEXT("bot ") : TEXT(""),
						*It->GetName().Right(6), It->GetVelocidadKmh(), It->VueltaActual, It->SiguienteCheckpoint,
						(F && F->IsLimitadorBoxes()) ? TEXT(" PIT") : TEXT(""), (F && F->IsEnParada()) ? TEXT(" PARADO") : TEXT(""));
				}
			}
			UE_LOG(LogCarreras, Display, TEXT("MEDIR clasificacion%s"), *Tabla);
			Frames = 0;
			Inicio = Ahora;
			PeorFrame = 0.0;
		}
		// acelerador suave para que el coche se mueva durante la medicion
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (ACarreraVehiculo* V = Cast<ACarreraVehiculo>(PC->GetPawn()))
			{
				if (!bChoquesEnlazados)
				{
					bChoquesEnlazados = true;
					V->GetMesh()->SetNotifyRigidBodyCollision(true);
					V->OnActorHit.AddDynamic(this, &ACarreraGameMode::AlChocarCoche);
					for (FBodyInstance* Cuerpo : V->GetMesh()->Bodies)
					{
						if (!Cuerpo) { continue; }
						UE_LOG(LogCarreras, Display, TEXT("MEDIR cuerpo %s colision=%d objeto=%d resp_static=%d ccd=%d simula=%d formas=%d limites=%s"),
							*Cuerpo->BodySetup->BoneName.ToString(), (int32)Cuerpo->GetCollisionEnabled(), (int32)Cuerpo->GetObjectType(),
							(int32)Cuerpo->GetResponseToChannel(ECC_WorldStatic), Cuerpo->bUseCCD ? 1 : 0, Cuerpo->IsInstanceSimulatingPhysics() ? 1 : 0,
							Cuerpo->GetBodySetup()->AggGeom.GetElementCount(), *Cuerpo->GetBodyBounds().ToString());
					}
				}
				if (bSalidaDada)
				{
					float Acel = 0.5f;
					FParse::Value(FCommandLine::Get(), TEXT("AcelMedir="), Acel);
					V->EntradaAcelerar(Acel);  // por la misma entrada que el jugador (respeta limitador y cambio)
					// -SubirCada=1.5: pulsa "subir marcha" cada X s, como si el jugador usara la tecla
					{
						static float SubirCada = -1.f, ProxSubir = 0.f;
						if (SubirCada < 0.f) { SubirCada = 0.f; FParse::Value(FCommandLine::Get(), TEXT("SubirCada="), SubirCada); }
						if (SubirCada > 0.f && GetWorld()->GetTimeSeconds() >= ProxSubir)
						{
							if (ProxSubir > 0.f) { V->EntradaSubirMarcha(); }
							ProxSubir = GetWorld()->GetTimeSeconds() + SubirCada;
						}
					}
					// aceleracion: velocidad cada medio segundo durante los primeros 14 s
					{
						static float TAcel = -1.f, ProxAcel = 0.f;
						if (TAcel < 0.f) { TAcel = GetWorld()->GetTimeSeconds(); }
						const float TA = GetWorld()->GetTimeSeconds() - TAcel;
						if (TA >= ProxAcel && TA < 14.f)
						{
							ProxAcel = TA + 0.5f;
							UE_LOG(LogCarreras, Display, TEXT("MEDIR acel t=%.1f vel=%.0f marcha=%d"), TA, V->GetVelocidadKmh(), V->GetMarcha());
						}
					}
					// -GiroMedir=0.8 -GiroDesde=8: desde ese segundo tras la salida gira con esa fuerza
					static float TSalida = -1.f;
					if (TSalida < 0.f) { TSalida = GetWorld()->GetTimeSeconds(); }
					float Giro = 0.f, Desde = 8.f;
					if (FParse::Value(FCommandLine::Get(), TEXT("GiroMedir="), Giro))
					{
						FParse::Value(FCommandLine::Get(), TEXT("GiroDesde="), Desde);
						const float TG = GetWorld()->GetTimeSeconds() - TSalida;
						V->GetVehicleMovementComponent()->SetSteeringInput(TG > Desde ? Giro : 0.f);
						static float ProxGiroLog = 0.f;
						if (TG >= ProxGiroLog && TG < Desde + 8.f)
						{
							ProxGiroLog = TG + 0.25f;
							const ACocheF1* F1 = Cast<ACocheF1>(V);
							UE_LOG(LogCarreras, Display, TEXT("MEDIR giro t=%.2f vel=%.0f deriva=%.1f guinada=%.0fgs alabeo=%.1f"), TG, V->GetVelocidadKmh(),
								F1 ? F1->GetAnguloDeriva() : 0.f, FMath::RadiansToDegrees(V->GetMesh()->GetPhysicsAngularVelocityInRadians().Z), V->GetActorRotation().Roll);
						}
					}
				}
			}
		}
	}
	// Pruebas: -IrEntradaBoxes=N pone al jugador N metros antes de la entrada a boxes, mirando hacia ella
	{
		static bool bHecho = false;
		float Metros = 0.f;
		if (!bHecho && GetWorld()->GetRealTimeSeconds() > 2.f && FParse::Value(FCommandLine::Get(), TEXT("IrEntradaBoxes="), Metros) && CarrilBoxes.Num() > 1 && Trazado.Num() > 10)
		{
			bHecho = true;
			if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
			{
				if (ACarreraVehiculo* V = Cast<ACarreraVehiculo>(PC->GetPawn()))
				{
					const int32 N = Trazado.Num();
					const int32 E = PuntoTrazadoCercano(CarrilBoxes[0]);
					const int32 I = ((E - FMath::RoundToInt(Metros * 100.f / 500.f)) % N + N) % N;
					const FVector Dir = (Trazado[(I + 1) % N] - Trazado[I]).GetSafeNormal2D();
					V->GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
					V->SetActorLocationAndRotation(Trazado[I] + FVector(0.f, 0.f, 80.f), Dir.Rotation(), false, nullptr, ETeleportType::ResetPhysics);
					UE_LOG(LogCarreras, Display, TEXT("MEDIR entrada boxes: carril[0]=%s trazado entrada=%d coche en %d"), *CarrilBoxes[0].ToString(), E, I);
				}
			}
		}
	}

	// Pruebas: -PilotoBoxes conduce al jugador siguiendo el carril de boxes y registra por donde va
	if (FParse::Param(FCommandLine::Get(), TEXT("PilotoBoxes")) && CarrilBoxes.Num() > 4)
	{
		if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (ACarreraVehiculo* V = Cast<ACarreraVehiculo>(PC->GetPawn()))
			{
				const FVector P = V->GetActorLocation();
				int32 C = 0;
				float Mejor = TNumericLimits<float>::Max();
				for (int32 i = 0; i < CarrilBoxes.Num(); ++i)
				{
					const float D = FVector::DistSquared2D(P, CarrilBoxes[i]);
					if (D < Mejor) { Mejor = D; C = i; }
				}
				const FVector Objetivo = CarrilBoxes[FMath::Min(C + 3, CarrilBoxes.Num() - 1)];
				const FVector Local = V->GetActorTransform().InverseTransformPosition(Objetivo);
				const float Angulo = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
				V->EntradaAcelerar(V->GetVelocidadKmh() < 110.f ? 0.7f : 0.f);
				V->GetVehicleMovementComponent()->SetSteeringInput(FMath::Clamp(Angulo / 25.f, -1.f, 1.f));
				static float ProxLog = 0.f;
				if (GetWorld()->GetTimeSeconds() >= ProxLog)
				{
					ProxLog = GetWorld()->GetTimeSeconds() + 0.5f;
					UE_LOG(LogCarreras, Display, TEXT("PILOTO t=%.1f vel=%.0f carril=%d dist=%.0f pos=%s"), GetWorld()->GetTimeSeconds(),
						V->GetVelocidadKmh(), C, FMath::Sqrt(Mejor), *P.ToString());
				}
			}
		}
	}

	// Pruebas: -CapturaEn=12,20 guarda capturas de pantalla en esos segundos (Saved/Screenshots)
	{
		static TArray<float> Capturas;
		static bool bCapturasLeidas = false;
		if (!bCapturasLeidas)
		{
			bCapturasLeidas = true;
			FString Lista;
			if (FParse::Value(FCommandLine::Get(), TEXT("CapturaEn="), Lista, false))
			{
				TArray<FString> Partes;
				Lista.ParseIntoArray(Partes, TEXT(","));
				for (const FString& P : Partes) { Capturas.Add(FCString::Atof(*P)); }
			}
		}
		if (Capturas.Num() > 0 && GetWorld()->GetRealTimeSeconds() >= Capturas[0])
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("captura_%.0f.png"), Capturas[0]), true, false);
			Capturas.RemoveAt(0);
		}
	}
	static float SalirTras = -1.f;
	static bool bLeido = false;
	if (!bLeido)
	{
		bLeido = true;
		FParse::Value(FCommandLine::Get(), TEXT("SalirTras="), SalirTras);
	}
	if (SalirTras > 0.f && GetWorld()->GetRealTimeSeconds() > SalirTras)
	{
		FPlatformMisc::RequestExit(false);
	}

	if (!bSalidaDada && GetWorld()->GetTimeSeconds() >= InicioCuentaAtras + DuracionCuentaAtras)
	{
		DarSalida();
	}
}

void ACarreraGameMode::DarSalida()
{
	bSalidaDada = true;
	TiempoSalida = GetWorld()->GetTimeSeconds();
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		It->SetPuedeConducir(true);
	}
	AlDarSalida.Broadcast();
}

void ACarreraGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		if (GI->bVieneDelMenu)
		{
			NumeroVueltas = FMath::Max(1, GI->Vueltas);
		}
	}

	InicioCuentaAtras = GetWorld()->GetTimeSeconds() + 1.f;
	if (!bUsarCuentaAtras)
	{
		DuracionCuentaAtras = 0.f;
		InicioCuentaAtras = GetWorld()->GetTimeSeconds();
	}

	int32 IndiceMax = -1;
	for (TActorIterator<ACarreraCheckpoint> It(GetWorld()); It; ++It)
	{
		IndiceMax = FMath::Max(IndiceMax, It->Indice);
	}
	NumeroCheckpoints = IndiceMax + 1;

	ColocarBoxes();
	PrepararTrazado();
	// Torres de luz a lo largo de los circuitos importados (los ACircuitoSpline traen sus farolas)
	if (!TActorIterator<ALucesPista>(GetWorld()) && TActorIterator<ATrazadoPista>(GetWorld()) && !FParse::Param(FCommandLine::Get(), TEXT("SinLuces")))
	{
		GetWorld()->SpawnActor<ALucesPista>(ALucesPista::StaticClass(), FTransform::Identity);
	}
	CalcularVelocidades();
	if (ATrazadoPista::ObtenerCarrilBoxes(GetWorld(), CarrilBoxes))
	{
		for (const FVector& P : CarrilBoxes)
		{
			CajaCarrilBoxes += P;
		}
		CajaCarrilBoxes = CajaCarrilBoxes.ExpandBy(FVector(800.f, 800.f, 5000.f));
		CrearMuroBoxes();
	}
	ColocarSenalesFrenado();
	CrearSegundoJugador();
	CrearBots();

	if (NumeroCheckpoints == 0)
	{
		UE_LOG(LogCarreras, Warning, TEXT("No hay ACarreraCheckpoint en el mapa: la carrera no contara vueltas."));
	}
}

void ACarreraGameMode::CheckpointAlcanzado(ACarreraVehiculo* Vehiculo, ACarreraCheckpoint* Checkpoint)
{
	if (!Vehiculo || !Checkpoint || Vehiculo->bCarreraTerminada || NumeroCheckpoints == 0)
	{
		return;
	}

	// Solo cuenta si es el checkpoint que toca (evita atajos y vueltas en reversa).
	if (Checkpoint->Indice != Vehiculo->SiguienteCheckpoint)
	{
		return;
	}

	const float Ahora = GetWorld()->GetTimeSeconds();

	Vehiculo->UltimoCheckpoint = Checkpoint->GetTransformReaparicion();
	Vehiculo->bTieneCheckpoint = true;
	Vehiculo->SiguienteCheckpoint = (Checkpoint->Indice + 1) % NumeroCheckpoints;

	if (!Checkpoint->EsMeta())
	{
		return;
	}

	if (Vehiculo->VueltaActual == 0)
	{
		// Primera vez que cruza la salida: arranca el cronometro.
		Vehiculo->VueltaActual = 1;
		Vehiculo->TiempoInicioVuelta = Ahora;
		AlEmpezarCarrera.Broadcast(Vehiculo);
		return;
	}

	const float TiempoVuelta = Ahora - Vehiculo->TiempoInicioVuelta;
	Vehiculo->TiemposVuelta.Add(TiempoVuelta);
	if (Vehiculo->MejorVuelta <= 0.f || TiempoVuelta < Vehiculo->MejorVuelta)
	{
		Vehiculo->MejorVuelta = TiempoVuelta;
	}
	AlCompletarVuelta.Broadcast(Vehiculo, Vehiculo->VueltaActual, TiempoVuelta);

	if (Vehiculo->VueltaActual >= NumeroVueltas)
	{
		float Total = 0.f;
		for (const float T : Vehiculo->TiemposVuelta)
		{
			Total += T;
		}
		Vehiculo->bCarreraTerminada = true;
		OrdenLlegada.AddUnique(Vehiculo);
		AlTerminarCarrera.Broadcast(Vehiculo, Total);
		return;
	}

	Vehiculo->VueltaActual++;
	Vehiculo->TiempoInicioVuelta = Ahora;
}

void ACarreraGameMode::AlChocarCoche(AActor* Propio, AActor* Otro, FVector Impulso, const FHitResult& Hit)
{
	const double Ahora = FPlatformTime::Seconds();
	const FString Nombre = Otro ? Otro->GetActorNameOrLabel() : FString();
	if (Ahora - UltimoChoqueLog < 0.25 || !Otro )
	{
		return;
	}
	UltimoChoqueLog = Ahora;
	UE_LOG(LogCarreras, Display, TEXT("MEDIR choque con %s (%s) en %s normal=%s vel=%.0fkmh"), *Otro->GetActorNameOrLabel(),
		Hit.Component.IsValid() ? *Hit.Component->GetName() : TEXT("?"), *Hit.ImpactPoint.ToCompactString(),
		*Hit.ImpactNormal.ToCompactString(), Propio->GetVelocity().Size() * 0.036f);
}

void ACarreraGameMode::ColocarBoxes()
{
	// Solo hace falta si se corre con un F1 y el mapa no tiene ya un box colocado a mano
	const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
	const UClass* Clase = (GI && GI->GetCocheActual().Clase) ? GI->GetCocheActual().Clase.Get() : DefaultPawnClass.Get();
	if (!Clase || !Clase->IsChildOf(ACocheF1::StaticClass()) || TActorIterator<AZonaPits>(GetWorld()) || FParse::Param(FCommandLine::Get(), TEXT("SinBoxes")))
	{
		return;
	}
	for (TActorIterator<ACarreraCheckpoint> It(GetWorld()); It; ++It)
	{
		if (!It->EsMeta())
		{
			continue;
		}
		// En la recta de meta, 45 m antes de la linea
		const FVector Adelante = It->GetActorForwardVector().GetSafeNormal2D();
		const FVector Pos = It->GetActorLocation() - Adelante * DistanciaBoxesAntesDeMeta;
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZonaPits* Box = GetWorld()->SpawnActor<AZonaPits>(Pos, Adelante.Rotation(), P))
		{
			Box->SetTamano(1400.f, FMath::Clamp(It->GetMedioAncho() * 1.1f, 500.f, 1000.f));
			UE_LOG(LogCarreras, Display, TEXT("MEDIR box colocado en %s"), *Box->GetActorLocation().ToCompactString());
		}
		break;
	}
}

// ---------------------------------------------------------------- Pantalla dividida

void ACarreraGameMode::CrearSegundoJugador()
{
	const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
	if (!GI || GI->GetNumeroJugadores() < 2 || GetGameInstance()->GetNumLocalPlayers() >= 2)
	{
		return;
	}
	FString Error;
	if (!GetGameInstance()->CreateLocalPlayer(-1, Error, true))
	{
		UE_LOG(LogCarreras, Warning, TEXT("No se pudo crear el jugador 2: %s"), *Error);
		return;
	}
}

float ACarreraGameMode::GetProgreso(const ACarreraVehiculo* V) const
{
	if (!V || NumeroCheckpoints == 0)
	{
		return 0.f;
	}
	if (Trazado.Num() > 10 && LargoVuelta > 0.f)
	{
		// distancia recorrida por la linea central desde la meta (en cm), mas las vueltas completas
		float D = DistanciaTrazado[PuntoTrazadoCercano(V->GetActorLocation())] - DistanciaMeta;
		D = FMath::Fmod(D + 2.f * LargoVuelta, LargoVuelta);
		if (V->VueltaActual == 0)
		{
			return D > LargoVuelta * 0.5f ? D - LargoVuelta : D;
		}
		// recien cruzada la meta, pero aun un pelo por detras de ella
		if (D > LargoVuelta * 0.8f && V->SiguienteCheckpoint == 1)
		{
			D -= LargoVuelta;
		}
		return (V->VueltaActual - 1) * LargoVuelta + D;
	}
	const int32 Pasados = (V->SiguienteCheckpoint + NumeroCheckpoints - 1) % NumeroCheckpoints;
	float Progreso = V->VueltaActual * NumeroCheckpoints + (V->VueltaActual == 0 ? 0 : Pasados);
	// dentro del tramo: cuanto mas cerca del siguiente checkpoint, mas adelante
	for (TActorIterator<ACarreraCheckpoint> It(GetWorld()); It; ++It)
	{
		if (It->Indice == V->SiguienteCheckpoint)
		{
			Progreso += 1.f - FMath::Clamp(FVector::Dist(It->GetActorLocation(), V->GetActorLocation()) / 100000.f, 0.f, 1.f);
			break;
		}
	}
	return Progreso;
}

int32 ACarreraGameMode::GetNumeroCoches() const
{
	int32 N = 0;
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		N += It->GetController() ? 1 : 0;
	}
	return N;
}

int32 ACarreraGameMode::GetPosicion(const ACarreraVehiculo* Vehiculo) const
{
	if (!Vehiculo)
	{
		return 1;
	}
	const int32 Llegada = OrdenLlegada.IndexOfByKey(Vehiculo);
	if (Llegada != INDEX_NONE)
	{
		return Llegada + 1;
	}
	int32 Posicion = 1 + OrdenLlegada.Num();
	const float Mio = GetProgreso(Vehiculo);
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		if (*It != Vehiculo && It->GetController() && !It->bCarreraTerminada && GetProgreso(*It) > Mio)
		{
			++Posicion;
		}
	}
	return Posicion;
}

// ---------------------------------------------------------------- Trazado, curvas y carteles de frenado

namespace
{
	constexpr float PasoTrazado = 500.f;   // cm entre puntos
	constexpr int32 VentanaCurva = 12;     // puntos (60 m) para medir cuanto gira

	float Rumbo(const TArray<FVector>& P, int32 i)
	{
		const int32 N = P.Num();
		const FVector D = P[(i + 1) % N] - P[(i - 1 + N) % N];
		return FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	}

	int32 PuntoMasCercano(const TArray<FVector>& P, const FVector& X)
	{
		int32 Mejor = 0;
		float MejorD = TNumericLimits<float>::Max();
		for (int32 i = 0; i < P.Num(); ++i)
		{
			const float D = FVector::DistSquared2D(P[i], X);
			if (D < MejorD) { MejorD = D; Mejor = i; }
		}
		return Mejor;
	}
}

void ACarreraGameMode::PrepararTrazado()
{
	Trazado.Reset();
	DistanciaTrazado.Reset();
	Curvas.Reset();
	if (!ATrazadoPista::ObtenerTrazado(GetWorld(), Trazado, MedioAnchoAsfalto, PasoTrazado) || Trazado.Num() < VentanaCurva * 3)
	{
		Trazado.Reset();
		return;
	}
	const int32 N = Trazado.Num();

	// Que el trazado vaya en el sentido de la carrera (del checkpoint 0 al 1)
	const ACarreraCheckpoint* Cp0 = nullptr;
	const ACarreraCheckpoint* Cp1 = nullptr;
	for (TActorIterator<ACarreraCheckpoint> It(GetWorld()); It; ++It)
	{
		if (It->Indice == 0) { Cp0 = *It; }
		if (It->Indice == 1) { Cp1 = *It; }
	}
	if (Cp0 && Cp1)
	{
		const int32 A = PuntoMasCercano(Trazado, Cp0->GetActorLocation());
		const int32 B = PuntoMasCercano(Trazado, Cp1->GetActorLocation());
		if ((B - A + N) % N > N / 2)
		{
			Algo::Reverse(Trazado);
		}
	}

	DistanciaTrazado.SetNum(N);
	DistanciaTrazado[0] = 0.f;
	for (int32 i = 1; i < N; ++i)
	{
		DistanciaTrazado[i] = DistanciaTrazado[i - 1] + FVector::Dist2D(Trazado[i], Trazado[i - 1]);
	}
	LargoVuelta = DistanciaTrazado[N - 1] + FVector::Dist2D(Trazado[N - 1], Trazado[0]);
	DistanciaMeta = Cp0 ? DistanciaTrazado[PuntoMasCercano(Trazado, Cp0->GetActorLocation())] : 0.f;

	// Cuanto gira la pista en los proximos 60 m desde cada punto
	TArray<float> Giro;
	Giro.SetNum(N);
	for (int32 i = 0; i < N; ++i)
	{
		Giro[i] = FMath::FindDeltaAngleDegrees(Rumbo(Trazado, i), Rumbo(Trazado, (i + VentanaCurva) % N));
	}
	// Una curva empieza donde ese giro pasa de 30 grados; se buscan desde un punto recto para no partir una curva
	int32 Inicio = 0;
	for (int32 i = 0; i < N; ++i)
	{
		if (FMath::Abs(Giro[i]) < 15.f) { Inicio = i; break; }
	}
	bool bEnCurva = false;
	for (int32 k = 0; k < N; ++k)
	{
		const int32 i = (Inicio + k) % N;
		const float G = FMath::Abs(Giro[i]);
		if (!bEnCurva && G >= 30.f)
		{
			bEnCurva = true;
			FCurva C;
			C.Indice = i;
			C.Sentido = Giro[i] > 0.f ? 1 : -1;
			// angulo maximo de esta curva
			for (int32 j = 0; j < VentanaCurva * 2; ++j)
			{
				C.Angulo = FMath::Max(C.Angulo, FMath::Abs(Giro[(i + j) % N]));
			}
			Curvas.Add(C);
		}
		else if (bEnCurva && G < 15.f)
		{
			bEnCurva = false;
		}
	}
	UE_LOG(LogCarreras, Display, TEXT("Trazado: %d puntos, %.0f m, %d curvas fuertes"), N, DistanciaTrazado.Last() / 100.f, Curvas.Num());
}

void ACarreraGameMode::ColocarSenalesFrenado()
{
	if (!bColocarSenalesFrenado || Curvas.Num() == 0 || TActorIterator<ASenalPista>(GetWorld()))
	{
		return;
	}
	const int32 N = Trazado.Num();
	const float Total = DistanciaTrazado.Last() + FVector::Dist2D(Trazado[0], Trazado.Last());
	auto DistanciaEntre = [&](int32 Desde, int32 Hasta)
	{
		float D = DistanciaTrazado[Hasta] - DistanciaTrazado[Desde];
		return D < 0.f ? D + Total : D;
	};
	auto Poner = [&](int32 i, float Lado, const FString& Texto, FLinearColor Panel, FLinearColor Color, float Ancho)
	{
		const FRotator Dir(0.f, Rumbo(Trazado, i), 0.f);
		const FVector Derecha = FRotationMatrix(Dir).GetUnitAxis(EAxis::Y);
		const FVector Pos = Trazado[i] + Derecha * Lado * (MedioAnchoAsfalto + 350.f) + FVector(0.f, 0.f, 300.f);
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (ASenalPista* S = GetWorld()->SpawnActor<ASenalPista>(Pos, Dir, P))
		{
			S->Configurar(Texto, Panel, Color, Ancho);
			S->PegarAlSuelo();
		}
	};

	int32 Puestas = 0;
	for (int32 c = 0; c < Curvas.Num(); ++c)
	{
		const FCurva& Cv = Curvas[c];
		// los carteles van por fuera de la curva: en una curva a la derecha, a la izquierda
		const float Fuera = -Cv.Sentido;
		// recta disponible desde la curva anterior
		const FCurva& Anterior = Curvas[(c - 1 + Curvas.Num()) % Curvas.Num()];
		const float Recta = Curvas.Num() > 1 ? DistanciaEntre(Anterior.Indice, Cv.Indice) - 80.f * 100.f : Total;
		// punto de giro: ~30 m despues de donde empieza a medirse la curva
		const int32 Giro = (Cv.Indice + VentanaCurva / 2) % N;

		if (Cv.Angulo >= 45.f)
		{
			for (const int32 Metros : { 150, 100, 50 })
			{
				if (Metros * 100.f > Recta) { continue; }
				const int32 Atras = FMath::RoundToInt(Metros * 100.f / 500.f);
				Poner((Giro - Atras + N) % N, Fuera, FString::FromInt(Metros), FLinearColor::White, FLinearColor(0.02f, 0.02f, 0.02f), 140.f);
				++Puestas;
			}
		}
		// flechas en la curva, hacia donde gira
		const FString Flechas = Cv.Sentido > 0 ? TEXT(">>>") : TEXT("<<<");
		for (const int32 Paso : { 2, 6 })
		{
			Poner((Giro + Paso) % N, Fuera, Flechas, FLinearColor(0.75f, 0.02f, 0.02f), FLinearColor::White, 230.f);
			++Puestas;
		}
	}
	UE_LOG(LogCarreras, Display, TEXT("Carteles de frenado colocados: %d"), Puestas);
}

void ACarreraGameMode::CrearMuroBoxes()
{
	const int32 N = CarrilBoxes.Num();
	if (N < 8 || Trazado.Num() < 10)
	{
		return;
	}
	AActor* Muro = GetWorld()->SpawnActor<AActor>(AActor::StaticClass(), FTransform::Identity);
	if (!Muro)
	{
		return;
	}
	USceneComponent* Raiz = NewObject<USceneComponent>(Muro, TEXT("Raiz"));
	Muro->SetRootComponent(Raiz);
	Raiz->RegisterComponent();
	const bool bVer = FParse::Param(FCommandLine::Get(), TEXT("VerMuroBoxes"));

	// Solo donde el carril ya esta separado de la pista (la entrada y la salida comparten asfalto)
	int32 Puestos = 0;
	float HuecoMax = -1e9f, HuecoMin = 1e9f;
	for (int32 i = 0; i + 1 < N; ++i)
	{
		const FVector A = CarrilBoxes[i];
		const FVector B = CarrilBoxes[i + 1];
		const FVector Medio = (A + B) * 0.5f;
		const FVector Dir = (B - A).GetSafeNormal2D();
		const float Largo = FVector::Dist2D(A, B);
		if (Largo < 1.f)
		{
			continue;
		}
		const int32 k = PuntoTrazadoCercano(Medio);
		if (!Trazado.IsValidIndex(k))
		{
			continue;
		}
		const float Hueco = FVector::Dist2D(Trazado[k], Medio) - MedioAnchoAsfalto;
		HuecoMax = FMath::Max(HuecoMax, Hueco);
		HuecoMin = FMath::Min(HuecoMin, Hueco);
		if (bVer && i % 5 == 0)
		{
			UE_LOG(LogCarreras, Display, TEXT("MURO i=%d k=%d hueco=%.0f pos=%s"), i, k, Hueco, *Medio.ToString());
		}
		// la entrada y la salida (curva final y primeros metros) quedan libres para poder meterse a boxes
		if (Hueco < 600.f || i < 50 || i > N - 50)
		{
			continue;
		}
		// lado del carril que mira hacia la pista
		FVector Normal(-Dir.Y, Dir.X, 0.f);
		if (FVector::DotProduct(Normal, Trazado[k] - Medio) < 0.f)
		{
			Normal = -Normal;
		}
		// pegado al borde de la pista (los puntos del carril van ~4 m desviados del asfalto real)
		const float Separacion = FMath::Max(Hueco - 150.f, 330.f);
		UBoxComponent* Caja = NewObject<UBoxComponent>(Muro);
		Caja->SetupAttachment(Raiz);
		Caja->SetBoxExtent(FVector(Largo * 0.5f + 25.f, 22.f, 110.f));
		Caja->SetWorldLocationAndRotation(Medio + Normal * Separacion + FVector(0.f, 0.f, 90.f), Dir.Rotation());
		Caja->SetCollisionProfileName(TEXT("BlockAll"));
		Caja->SetHiddenInGame(!bVer);
		Caja->ShapeColor = FColor::Cyan;
		Caja->RegisterComponent();
		++Puestos;
	}
	UE_LOG(LogCarreras, Display, TEXT("Muro de boxes: %d tramos con colision (carril %d puntos, hueco %.0f..%.0f cm, medio ancho %.0f)"),
		Puestos, N, HuecoMin, HuecoMax, MedioAnchoAsfalto);
}

float ACarreraGameMode::GetDistanciaEntradaBoxes(const ACarreraVehiculo* Vehiculo) const
{
	if (!Vehiculo || CarrilBoxes.Num() < 2 || Trazado.Num() < 10 || DistanciaTrazado.Num() != Trazado.Num())
	{
		return -1.f;
	}
	const int32 N = Trazado.Num();
	const float Total = DistanciaTrazado.Last() + FVector::Dist2D(Trazado[0], Trazado.Last());
	const int32 Entrada = PuntoTrazadoCercano(CarrilBoxes[0]);
	const int32 Aqui = PuntoTrazadoCercano(Vehiculo->GetActorLocation());
	float D = DistanciaTrazado[Entrada] - DistanciaTrazado[Aqui];
	if (D < 0.f) { D += Total; }
	return D / 100.f;
}

void ACarreraGameMode::GetClasificacion(TArray<ACarreraVehiculo*>& Out) const
{
	Out.Reset();
	TMap<const ACarreraVehiculo*, int32> Pos;
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		if (It->GetController())
		{
			Out.Add(*It);
			Pos.Add(*It, GetPosicion(*It));
		}
	}
	Out.Sort([&Pos](const ACarreraVehiculo& A, const ACarreraVehiculo& B) { return Pos[&A] < Pos[&B]; });
}

float ACarreraGameMode::GetDiferencia(const ACarreraVehiculo* Vehiculo, const ACarreraVehiculo* Referencia, int32& OutVueltas) const
{
	OutVueltas = 0;
	if (!Vehiculo || !Referencia || Vehiculo == Referencia)
	{
		return 0.f;
	}
	const float D = FMath::Max(0.f, GetProgreso(Referencia) - GetProgreso(Vehiculo));
	if (LargoVuelta > 0.f && D >= LargoVuelta)
	{
		OutVueltas = FMath::FloorToInt(D / LargoVuelta);
		return 0.f;
	}
	// velocidad media de carrera del coche de detras (estable, no salta con cada frenada)
	const float T = FMath::Max(GetSegundosDesdeSalida(), 1.f);
	const float Media = FMath::Max(GetProgreso(Vehiculo) / T, 2500.f);
	return D / Media;
}

bool ACarreraGameMode::GetProximaCurva(const ACarreraVehiculo* Vehiculo, float& OutDistancia, int32& OutSentido, float& OutAngulo, int32* OutNumero) const
{
	if (!Vehiculo || Curvas.Num() == 0)
	{
		return false;
	}
	const int32 N = Trazado.Num();
	const int32 Aqui = PuntoMasCercano(Trazado, Vehiculo->GetActorLocation());
	// solo si va en el sentido de la carrera
	const FVector Dir = (Trazado[(Aqui + 1) % N] - Trazado[(Aqui - 1 + N) % N]).GetSafeNormal2D();
	if (FVector::DotProduct(Dir, Vehiculo->GetActorForwardVector()) < 0.3f)
	{
		return false;
	}
	const float Total = DistanciaTrazado.Last() + FVector::Dist2D(Trazado[0], Trazado.Last());
	float Mejor = TNumericLimits<float>::Max();
	float ApiceMejor = 0.f;
	auto DesdeMeta = [&](const FCurva& C)
	{
		return FMath::Fmod(DistanciaTrazado[(C.Indice + VentanaCurva / 2) % N] - DistanciaMeta + 2.f * Total, Total);
	};
	for (const FCurva& Cv : Curvas)
	{
		const int32 Giro = (Cv.Indice + VentanaCurva / 2) % N;
		float D = DistanciaTrazado[Giro] - DistanciaTrazado[Aqui];
		if (D < 0.f) { D += Total; }
		if (D < Mejor)
		{
			Mejor = D;
			OutSentido = Cv.Sentido;
			OutAngulo = Cv.Angulo;
			ApiceMejor = DesdeMeta(Cv);
		}
	}
	if (OutNumero)
	{
		// numero de curva contando desde la linea de meta, como en los mapas del circuito
		*OutNumero = 1;
		for (const FCurva& Cv : Curvas)
		{
			*OutNumero += DesdeMeta(Cv) < ApiceMejor - 1.f ? 1 : 0;
		}
	}
	OutDistancia = Mejor;
	return Mejor < TNumericLimits<float>::Max();
}
