#include "Carrera/CarreraGameMode.h"
#include "PhysicsEngine/PhysicsSettings.h"
#include "Core/AjustesJuego.h"
#include "Core/Medidor.h"
#include "Misc/FileHelper.h"
#include "Components/AudioComponent.h"
#include "Particles/ParticleSystemComponent.h"
#include "Components/LightComponent.h"
#include "Carrera/CarreraCheckpoint.h"
#include "Carrera/CarreraPlayerController.h"
#include "Carrera/ZonaPits.h"
#include "UI/Escuderias.h"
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
#include "Camera/CameraActor.h"
#include "Algo/Reverse.h"
#include "RHI.h"
#include "UnrealClient.h"
#include "PhysicsEngine/BodySetup.h"
#include "Misc/CommandLine.h"
#include "ChaosVehicleMovementComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/BoxComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/ExponentialHeightFog.h"
#include "Carrera/ReproductorCarrera.h"
#include "Carrera/SafetyCar.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Sound/SoundBase.h"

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
	if (GI && GI->bCampeonatoActivo)
	{
		// campeonato: en la clasificacion se sale el primero (solo); en la carrera, desde el puesto conseguido
		const int32 Puesto = GI->Parrilla.IndexOfByKey(0);
		return (!GI->bSesionClasificacion && Puesto != INDEX_NONE) ? Puesto : 0;
	}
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
	// Casillas a lo largo del trazado (hacia atras desde la salida): en circuitos con la salida en curva
	// (Spa) una fila recta acababa en la hierba o contra el muro de boxes.
	{
		TArray<FVector> Linea = Trazado;
		float MedioAncho = 600.f;
		if (Linea.Num() < 10)
		{
			ATrazadoPista::ObtenerTrazado(GetWorld(), Linea, MedioAncho, 500.f);
		}
		const int32 N = Linea.Num();
		if (N >= 10)
		{
			int32 Cerca = 0;
			float Mejor = TNumericLimits<float>::Max();
			for (int32 i = 0; i < N; ++i)
			{
				const float D = FVector::DistSquared2D(Linea[i], Base.GetLocation());
				if (D < Mejor) { Mejor = D; Cerca = i; }
			}
			// el trazado va en el sentido de la carrera: se comprueba con el rumbo de la salida
			const FVector Sentido = (Linea[(Cerca + 1) % N] - Linea[(Cerca + N - 1) % N]).GetSafeNormal2D();
			const int32 Paso = FVector::DotProduct(Sentido, Base.GetRotation().GetForwardVector()) >= 0.f ? -1 : 1;
			// desfase de la salida respecto a la linea (lateral, a lo largo y altura) para conservarlo en cada casilla
			const FVector LadoCerca = FVector::CrossProduct(FVector::UpVector, Sentido * (Paso < 0 ? 1.f : -1.f));
			const FVector Delta = Base.GetLocation() - Linea[Cerca];
			const float LatBase = FVector::DotProduct(Delta, LadoCerca);
			const float Adelante = FVector::DotProduct(Delta, Sentido * (Paso < 0 ? 1.f : -1.f));
			const float AlturaExtra = Delta.Z;
			if (Casilla == 0)
			{
				UE_LOG(LogCarreras, Display, TEXT("Parrilla: salida %s, punto %d del trazado %s, lateral %.0f, adelante %.0f"),
					*Base.GetLocation().ToString(), Cerca, *Linea[Cerca].ToString(), LatBase, Adelante);
			}
			float Falta = FMath::Max(0.f, 800.f * Casilla - Adelante);
			int32 i = Cerca;
			FVector Pos = Linea[Cerca];
			for (int32 Vueltas = 0; Falta > 0.f && Vueltas < N; ++Vueltas)
			{
				const int32 j = (i + Paso + N) % N;
				const float Tramo = FVector::Dist(Pos, Linea[j]);
				if (Tramo >= Falta)
				{
					Pos = Pos + (Linea[j] - Pos).GetSafeNormal() * Falta;
					break;
				}
				Falta -= Tramo;
				Pos = Linea[j];
				i = j;
			}
			FVector Frente = (Linea[(i - Paso + N) % N] - Linea[(i + Paso + N) % N]).GetSafeNormal2D();
			if (Frente.IsNearlyZero())
			{
				Frente = Base.GetRotation().GetForwardVector().GetSafeNormal2D();
			}
			const FRotator Rumbo = Frente.Rotation();
			const FVector Lado = FRotationMatrix(Rumbo).GetUnitAxis(EAxis::Y);
			Base.SetLocation(Pos + Lado * (LatBase + (Casilla % 2 == 0 ? -240.f : 240.f)) + FVector(0.f, 0.f, AlturaExtra));
			Base.SetRotation(FRotator(0.f, Rumbo.Yaw, 0.f).Quaternion());
			return Base;
		}
	}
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
	// Dos coches por equipo, como en la F1: cada carroceria sale dos veces (7 -> 14 coches),
	// descontando las que ya llevan los jugadores; el orden de salida se baraja.
	TArray<int32> Asientos;
	for (int32 v = 0; v < 2; ++v)
	{
		for (int32 c = 0; c < F1s.Num(); ++c)
		{
			Asientos.Add(c);
		}
	}
	for (int32 j = 0; j < GI->GetNumeroJugadores(); ++j)
	{
		const FInfoCoche InfoJ = GI->GetCocheJugador(j);
		const int32 Idx = F1s.IndexOfByPredicate([&](const FInfoCoche& C) { return C.Clase == InfoJ.Clase; });
		if (Idx != INDEX_NONE)
		{
			Asientos.RemoveSingle(Idx);
		}
	}
	for (int32 i = Asientos.Num() - 1; i > 0; --i)
	{
		Asientos.Swap(i, FMath::RandRange(0, i));
	}
	// campeonato: los pilotos fijos del campeonato, cada uno en la casilla que le dio la clasificacion
	const bool bCamp = GI->bCampeonatoActivo && !GI->bSesionClasificacion && GI->Parrilla.Num() == GI->Pilotos.Num();
	TArray<int32> PilotosBot;
	if (bCamp)
	{
		for (const int32 Ip : GI->Parrilla)
		{
			if (Ip != 0) { PilotosBot.Add(Ip); }
		}
	}
	int32 Casilla = 0;
	for (int32 b = 0; b < Bots; ++b)
	{
		const int32 IdxP = PilotosBot.IsValidIndex(b) ? PilotosBot[b] : -1;
		int32 MiCasilla = 0;
		if (IdxP >= 0)
		{
			MiCasilla = GI->Parrilla.IndexOfByKey(IdxP);
		}
		else
		{
			while (Ocupadas.Contains(Casilla))
			{
				++Casilla;
			}
			MiCasilla = Casilla++;
		}
		const FInfoCoche& Info = (IdxP >= 0 && GI->Coches.IsValidIndex(GI->Pilotos[IdxP].Coche))
			? GI->Coches[GI->Pilotos[IdxP].Coche] : F1s[Asientos.IsValidIndex(b) ? Asientos[b] : b % F1s.Num()];
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		FTransform T = CasillaParrilla(MiCasilla);
		T.AddToTranslation(FVector(0.f, 0.f, 30.f));
		ACarreraVehiculo* Coche = GetWorld()->SpawnActor<ACarreraVehiculo>(Info.Clase, T, P);
		if (!Coche)
		{
			continue;
		}
		Coche->ConfigurarComoBot();
		{
			// pilotos inventados para la torre de posiciones
			static const TCHAR* Nombres[] = { TEXT("VAL"), TEXT("NOR"), TEXT("MRC"), TEXT("OKA"), TEXT("DUV"), TEXT("HRT"), TEXT("ARJ"), TEXT("KOW"), TEXT("FER"),
				TEXT("BRA"), TEXT("SIL"), TEXT("TAK"), TEXT("LUN"), TEXT("ROV"), TEXT("ZEP"), TEXT("QUI"), TEXT("ELM"), TEXT("PAX"), TEXT("IBR"), TEXT("GOM"), TEXT("YAN") };
			static const int32 Dorsales[] = { 8, 12, 19, 21, 29, 36, 47, 58, 72, 3, 6, 10, 15, 24, 33, 41, 52, 66, 77, 84, 91 };
			Coche->NombrePiloto = Nombres[b % UE_ARRAY_COUNT(Nombres)];
			Coche->Dorsal = Dorsales[b % UE_ARRAY_COUNT(Dorsales)];
			if (IdxP >= 0)
			{
				Coche->NombrePiloto = GI->Pilotos[IdxP].Nombre;
				Coche->Dorsal = GI->Pilotos[IdxP].Dorsal;
				Coche->IndicePiloto = IdxP;
			}
		}
		AControladorBot* Bot = GetWorld()->SpawnActor<AControladorBot>(AControladorBot::StaticClass(), T, P);
		if (Bot)
		{
			// los de delante algo mas rapidos; nadie es perfecto
			// ritmo segun la dificultad elegida: novato 0.80, amateur 0.90, profesional 0.96, leyenda 1.00
			static const float Base[] = { 0.80f, 0.90f, 0.96f, 1.00f };
			static const float Dispersion[] = { 0.020f, 0.014f, 0.008f, 0.004f };
			const UCarreraGameInstance* GIB = GetGameInstance<UCarreraGameInstance>();
			const int32 Nivel = GIB ? GIB->GetDificultadIA() : 1;
			Bot->Habilidad = FMath::Clamp(Base[Nivel] - Dispersion[Nivel] * b * 8.f / FMath::Max(8, Bots - 1) + FMath::FRandRange(-0.01f, 0.01f), 0.70f, 1.02f);
			if (IdxP >= 0)
			{
				Bot->Habilidad = FMath::Clamp(GI->HabilidadPiloto(IdxP) + FMath::FRandRange(-0.004f, 0.004f), 0.70f, 1.02f);
			}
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
	// en mojado los bots van con intermedios/lluvia: menos agarre lateral y frenadas mas largas
	const float FactorClima = UCarreraGameInstance::HayLluvia(this) ? 0.84f : 1.f;
	const float Lateral = BotsAgarreG * FactorClima * 980.f;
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
	const float Frenada = BotsFrenadaG * FactorClima * 980.f;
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
	Medidor::FTramo TramoMedidor(Medidor::GameMode);
	Super::Tick(DeltaSeconds);
	ActualizarBanderas(DeltaSeconds);

	// Pruebas de IA: -MedirChoques apunta cada contacto entre dos coches (cajas solapadas; uno por pareja y segundo)
	static const bool bMedirChoques = FParse::Param(FCommandLine::Get(), TEXT("MedirChoques"));
	if (bMedirChoques && HaDadoSalida())
	{
		static TMap<FString, float> Ultimo;
		TArray<ACarreraVehiculo*> Todos;
		for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It) { Todos.Add(*It); }
		const float Ahora = GetWorld()->GetTimeSeconds();
		for (int32 a = 0; a < Todos.Num(); ++a)
		{
			for (int32 b = a + 1; b < Todos.Num(); ++b)
			{
				const FVector L = Todos[a]->GetActorTransform().InverseTransformPositionNoScale(Todos[b]->GetActorLocation());
				if (FMath::Abs(L.X) < 500.f && FMath::Abs(L.Y) < 190.f && FMath::Abs(L.Z) < 150.f)
				{
					const FString Clave = Todos[a]->GetName() + Todos[b]->GetName();
					if (!Ultimo.Contains(Clave) || Ahora - Ultimo[Clave] > 1.f)
					{
						Ultimo.Add(Clave, Ahora);
						FFileHelper::SaveStringToFile(FString::Printf(TEXT("%.1f %s %s kmh=%.0f,%.0f\n"), Ahora, *Todos[a]->GetName(), *Todos[b]->GetName(),
							Todos[a]->GetVelocity().Size() * 0.036f, Todos[b]->GetVelocity().Size() * 0.036f),
							*(FPaths::ProjectSavedDir() / TEXT("choques.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
					}
				}
			}
		}
	}

	// Pruebas de rendimiento: -PruebaSinAnim / -PruebaSinSonido / -PruebaSinEfectos apagan eso en los bots (a los 5 s)
	{
		static bool bAplicado = false;
		if (!bAplicado && GetWorld()->GetTimeSeconds() > 5.f)
		{
			bAplicado = true;
			const bool bAnim = FParse::Param(FCommandLine::Get(), TEXT("PruebaSinAnim"));
			const bool bSon = FParse::Param(FCommandLine::Get(), TEXT("PruebaSinSonido"));
			const bool bEfe = FParse::Param(FCommandLine::Get(), TEXT("PruebaSinEfectos"));
			for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
			{
				if (!It->EsBot()) { continue; }
				if (bAnim) { It->GetMesh()->bPauseAnims = true; It->GetMesh()->SetComponentTickInterval(1.f); }
				TInlineComponentArray<UActorComponent*> Comps(*It);
				for (UActorComponent* C : Comps)
				{
					if (bSon && C->IsA<UAudioComponent>()) { Cast<UAudioComponent>(C)->Stop(); C->Deactivate(); C->SetComponentTickEnabled(false); }
					if (bEfe && (C->IsA<UFXSystemComponent>())) { C->Deactivate(); C->SetComponentTickEnabled(false); }
					if (bEfe && C->IsA<ULightComponent>()) { Cast<ULightComponent>(C)->SetVisibility(false); }
				}
			}
		}
	}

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
			// tambien a un archivo: en Shipping no hay log (Saved/rendimiento.txt junto al juego o en AppData)
			{
				int32 NumCoches = 0;
				for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It) { ++NumCoches; }
				const FString Linea = FString::Printf(TEXT("%.0f s  fps=%.1f  peor=%.0fms  juego=%.1fms  render=%.1fms  gpu=%.1fms  coches=%d\n"),
					GetWorld()->GetRealTimeSeconds(), Frames / (Ahora - Inicio), PeorFrame * 1000.0, FPlatformTime::ToMilliseconds(GGameThreadTime),
					FPlatformTime::ToMilliseconds(GRenderThreadTime), FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()), NumCoches);
				FString Partes;
				for (int32 k = 0; k < Medidor::Num; ++k)
				{
					Partes += FString::Printf(TEXT(" %s=%.2f"), Medidor::Nombres[k], Medidor::Acumulado[k] * 1000.0 / FMath::Max(Frames, 1));
					Medidor::Acumulado[k] = 0.0;
				}
				FFileHelper::SaveStringToFile(Linea.LeftChop(1) + TEXT(" |") + Partes + TEXT("\n"), *(FPaths::ProjectSavedDir() / TEXT("rendimiento.txt")),
					FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
			}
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
					V->SetActorLocationAndRotation(Trazado[I] + FVector(0.f, 0.f, 80.f), Dir.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
				V->GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
					UE_LOG(LogCarreras, Display, TEXT("MEDIR entrada boxes: carril[0]=%s trazado entrada=%d coche en %d"), *CarrilBoxes[0].ToString(), E, I);
				}
			}
		}
	}

	// Pruebas: -FinalPrueba=T termina la carrera del jugador a los T segundos (para ver la animacion final)
	{
		float TFin = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("FinalPrueba="), TFin) && GetWorld()->GetTimeSeconds() > TFin)
		{
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			ACarreraVehiculo* V = PC ? Cast<ACarreraVehiculo>(PC->GetPawn()) : nullptr;
			if (V && !V->bCarreraTerminada)
			{
				V->TiemposVuelta = { 92.314f, 90.871f, 91.502f };
				V->MejorVuelta = 90.871f;
				V->bCarreraTerminada = true;
				OrdenLlegada.AddUnique(V);
				ApuntarCampeonato(V);
			}
		}
	}

	// Pruebas: -VistaAerea=X,Y,Z pone una camara cenital fija (para revisar el trazado desde arriba)
	{
		FString Vista;
		static TWeakObjectPtr<ACameraActor> CamAerea;
		if (FParse::Value(FCommandLine::Get(), TEXT("VistaAerea="), Vista, false) && GetWorld()->GetTimeSeconds() > 2.f)
		{
			TArray<FString> Partes;
			Vista.ParseIntoArray(Partes, TEXT(","));
			if (!CamAerea.IsValid() && Partes.Num() == 3)
			{
				const FVector Pos(FCString::Atof(*Partes[0]), FCString::Atof(*Partes[1]), FCString::Atof(*Partes[2]));
				CamAerea = GetWorld()->SpawnActor<ACameraActor>(Pos, FRotator(-90.f, 0.f, 0.f));
			}
			APlayerController* PC = GetWorld()->GetFirstPlayerController();
			if (PC && CamAerea.IsValid() && PC->GetViewTarget() != CamAerea.Get())
			{
				PC->SetViewTarget(CamAerea.Get());
			}
		}
	}

	// Pruebas: -VerBot sigue al primer bot con una camara de persecucion (para revisar spray, efectos y pilotaje de la IA)
	if (FParse::Param(FCommandLine::Get(), TEXT("VerBot")) && GetWorld()->GetTimeSeconds() > 1.f)
	{
		static TWeakObjectPtr<ACameraActor> CamBot;
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		// el bot que va primero (asi se ve tambien el safety car delante de el)
		TArray<ACarreraVehiculo*> OrdenVer;
		GetClasificacion(OrdenVer);
		for (ACarreraVehiculo* B : OrdenVer)
		{
			if (PC && B->EsBot())
			{
				if (!CamBot.IsValid())
				{
					CamBot = GetWorld()->SpawnActor<ACameraActor>();
				}
				const FVector Foco = B->GetActorLocation() + FVector(0.f, 0.f, 60.f);
				const FVector Pos = Foco - B->GetActorForwardVector() * 750.f + FVector(0.f, 0.f, 220.f);
				CamBot->SetActorLocationAndRotation(Pos, (Foco - Pos).Rotation());
				if (PC->GetViewTarget() != CamBot.Get()) { PC->SetViewTarget(CamBot.Get()); }
				break;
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
				FVector Objetivo = CarrilBoxes[FMath::Min(C + 3, CarrilBoxes.Num() - 1)];
				// como los bots: al acercarse a su box, apuntar a la linea del box
				if (AZonaPits* BoxP = GetBoxDe(V))
				{
					const FVector DirB = BoxP->GetActorForwardVector().GetSafeNormal2D();
					const float DB = FVector::DotProduct(BoxP->GetActorLocation() - P, DirB);
					if (DB > -300.f && DB < 7000.f)
					{
						const FVector EnBox = BoxP->GetActorLocation() + DirB * FMath::Max(450.f, DB * 0.3f);
						Objetivo = FMath::Lerp(Objetivo, EnBox, FMath::Clamp((7000.f - DB) / 3000.f, 0.f, 1.f));
					}
				}
				const FVector Local = V->GetActorTransform().InverseTransformPosition(Objetivo);
				const float Angulo = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
				// frena hasta pararse en el cuadro de boxes mas cercano que tenga delante
				float VelObjetivo = 110.f;
				if (AZonaPits* MiBox = GetBoxDe(V))
				{
					const FVector Rel = V->GetActorTransform().InverseTransformPosition(MiBox->GetActorLocation());
					if (Rel.X > -150.f && FMath::Abs(Rel.Y) < 1500.f)
					{
						VelObjetivo = FMath::Min(VelObjetivo, Rel.X < 120.f ? 0.f : FMath::Max(10.f, Rel.X / 45.f));
					}
				}
				const float Kmh = V->GetVelocidadKmh();
				V->EntradaAcelerar(Kmh < VelObjetivo - 3.f ? 0.7f : 0.f);
				V->EntradaFrenar(Kmh > VelObjetivo + 3.f || VelObjetivo <= 0.f ? 1.f : 0.f);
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

	// Pruebas: -PilotoPista conduce a los jugadores por el trazado con el perfil de velocidades de los bots
	// (para ver en capturas lo que solo sale conduciendo: guia de curva, medidor de frenada...)
	static const bool bPilotoPista = FParse::Param(FCommandLine::Get(), TEXT("PilotoPista"));
	if (bPilotoPista && bSalidaDada && Trazado.Num() > 10 && VelocidadTrazado.Num() == Trazado.Num())
	{
		const int32 N = Trazado.Num();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			ACarreraVehiculo* V = It->Get() ? Cast<ACarreraVehiculo>(It->Get()->GetPawn()) : nullptr;
			if (!V)
			{
				continue;
			}
			const int32 C = PuntoTrazadoCercano(V->GetActorLocation());
			const FVector Local = V->GetActorTransform().InverseTransformPosition(Trazado[(C + 8) % N]);
			const float Angulo = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
			static const float Factor = [] { float F = 0.9f; FParse::Value(FCommandLine::Get(), TEXT("PilotoFactor="), F); return F; }();
			const float Objetivo = VelocidadTrazado[(C + 2) % N] * 0.036f * Factor;
			const float Kmh = V->GetVelocidadKmh();
			V->EntradaAcelerar(Kmh < Objetivo ? 1.f : 0.f);
			V->EntradaFrenar(Kmh > Objetivo + 8.f ? 1.f : 0.f);
			V->GetVehicleMovementComponent()->SetSteeringInput(FMath::Clamp(Angulo / 20.f, -1.f, 1.f));
		}
	}

	// Vuelta de honor: los jugadores que ya cruzaron la meta siguen rodando despacio por el trazado,
	// sin pararse en la recta (asi no se amontonan los coches que llegan detras)
	if (Trazado.Num() > 10 && VelocidadTrazado.Num() == Trazado.Num())
	{
		const int32 N = Trazado.Num();
		for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
		{
			ACarreraVehiculo* V = It->Get() ? Cast<ACarreraVehiculo>(It->Get()->GetPawn()) : nullptr;
			if (!V || !V->bCarreraTerminada || V->bEnRepeticion)
			{
				continue;
			}
			V->bVueltaHonor = true;
			const FVector P = V->GetActorLocation();
			const int32 C = PuntoTrazadoCercano(P);
			const FVector Local = V->GetActorTransform().InverseTransformPosition(Trazado[(C + 8) % N]);
			const float Angulo = FMath::RadiansToDegrees(FMath::Atan2(Local.Y, Local.X));
			float Objetivo = FMath::Min(VelocidadTrazado[(C + 2) % N] * 0.036f * 0.75f, 110.f);
			// sin echarse encima del coche de delante
			for (TActorIterator<ACarreraVehiculo> Ot(GetWorld()); Ot; ++Ot)
			{
				if (*Ot == V) continue;
				const FVector L = V->GetActorTransform().InverseTransformPositionNoScale(Ot->GetActorLocation());
				if (L.X > 0.f && L.X < 2500.f && FMath::Abs(L.Y) < 260.f)
				{
					Objetivo = FMath::Min(Objetivo, FMath::Max(0.f, Ot->GetVelocidadKmh() * (L.X < 1200.f ? 0.8f : 1.f) - (L.X < 700.f ? 20.f : 0.f)));
				}
			}
			const float Kmh = V->GetVelocidadKmh();
			V->ConducirAutomatico(Kmh < Objetivo - 2.f ? 0.6f : 0.f, Kmh > Objetivo + 6.f ? 0.7f : 0.f, FMath::Clamp(Angulo / 20.f, -1.f, 1.f));
		}
	}

	// Pruebas: -ComandoEn=30 -Comando=stat+dumpframe+-ms=0.3 ejecuta un comando de consola a los 30 s (+ = espacio)
	{
		static float ComandoEn = [] { float T = -1.f; FParse::Value(FCommandLine::Get(), TEXT("ComandoEn="), T); return T; }();
		if (ComandoEn > 0.f && GetWorld()->GetRealTimeSeconds() >= ComandoEn)
		{
			ComandoEn = -1.f;
			FString Cmd;
			if (FParse::Value(FCommandLine::Get(), TEXT("Comando="), Cmd) && GEngine)
			{
				Cmd.ReplaceInline(TEXT("+"), TEXT(" "));
				GEngine->Exec(GetWorld(), *Cmd);
			}
		}
	}
	// Pruebas: -PausaEn=8 abre el menu de pausa a los 8 s (el GameMode sigue contando para las capturas)
	{
		static float PausaEn = [] { float T = -1.f; FParse::Value(FCommandLine::Get(), TEXT("PausaEn="), T); return T; }();
		if (PausaEn > 0.f && GetWorld()->GetRealTimeSeconds() >= PausaEn)
		{
			PausaEn = -1.f;
			SetTickableWhenPaused(true);
			if (ACarreraPlayerController* PCp = Cast<ACarreraPlayerController>(GetWorld()->GetFirstPlayerController()))
			{
				PCp->AlternarPausa();
			}
		}
		if (PausaEn < 0.f && GetWorld()->IsPaused())
		{
			// en pausa solo se atienden las capturas y la salida de las pruebas
			static float CapturaPausa = [] { float T = -1.f; FString L; if (FParse::Value(FCommandLine::Get(), TEXT("CapturaEn="), L, false)) { T = FCString::Atof(*L.Right(L.Len() - L.Find(TEXT(","), ESearchCase::IgnoreCase, ESearchDir::FromEnd) - 1)); } return T; }();
			if (CapturaPausa > 0.f && GetWorld()->GetRealTimeSeconds() >= CapturaPausa)
			{
				FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("captura_%.0f.png"), CapturaPausa), true, false);
				CapturaPausa = -1.f;
			}
			float Salir = -1.f;
			FParse::Value(FCommandLine::Get(), TEXT("SalirTras="), Salir);
			if (Salir > 0.f && GetWorld()->GetRealTimeSeconds() > Salir)
			{
				FPlatformMisc::RequestExit(false);
			}
			return;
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
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("captura_%s.png"), *FString::SanitizeFloat(Capturas[0]).Replace(TEXT("."), TEXT("_"))), true, false);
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
	// rugido de la salida (grabacion real con el eco del circuito)
	if (USoundBase* Rugido = LoadObject<USoundBase>(nullptr, TEXT("/Game/JuegoCarreras/Audio/F1_Salida.F1_Salida")))
	{
		UGameplayStatics::PlaySound2D(this, Rugido, 0.55f * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos));
	}
	for (TActorIterator<ACarreraVehiculo> It(GetWorld()); It; ++It)
	{
		It->SetPuedeConducir(true);
	}
	AlDarSalida.Broadcast();
}

void ACarreraGameMode::BeginPlay()
{
	{
		// pruebas de rendimiento: -Subpaso=0.0166 cambia el paso maximo de la fisica
		float Subpaso = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("Subpaso="), Subpaso) && Subpaso > 0.f)
		{
			UPhysicsSettings::Get()->MaxSubstepDeltaTime = Subpaso;
			UE_LOG(LogTemp, Display, TEXT("Subpaso de fisica: %.4f"), Subpaso);
		}
	}
	Super::BeginPlay();

	if (const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		if (GI->bVieneDelMenu)
		{
			NumeroVueltas = FMath::Max(1, GI->Vueltas);
		}
		if (GI->bCampeonatoActivo && GI->bSesionClasificacion)
		{
			NumeroVueltas = 2;   // clasificacion: una vuelta para coger ritmo y otra lanzada (cuenta la mejor)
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
	// Ambiente de carrera: algo mas de color y contraste, bloom suave, vineta ligera y poco desenfoque de
	// movimiento (el de serie emborronaba el coche y la pista). No toca la exposicion (la lleva ACicloDia).
	if (!FParse::Param(FCommandLine::Get(), TEXT("SinAmbiente")))
	{
		if (APostProcessVolume* PP = GetWorld()->SpawnActor<APostProcessVolume>())
		{
			PP->bUnbound = true;
			PP->Priority = -1.f;   // por debajo de cualquier volumen que ya traiga el mapa
			FPostProcessSettings& S = PP->Settings;
			S.bOverride_ColorSaturation = true;   S.ColorSaturation = FVector4(1.08f, 1.08f, 1.1f, 1.f);
			S.bOverride_ColorContrast = true;     S.ColorContrast = FVector4(1.06f, 1.06f, 1.06f, 1.f);
			S.bOverride_BloomIntensity = true;    S.BloomIntensity = 0.85f;
			S.bOverride_VignetteIntensity = true; S.VignetteIntensity = 0.42f;
			S.bOverride_MotionBlurAmount = true;  S.MotionBlurAmount = 0.22f;
			S.bOverride_MotionBlurMax = true;     S.MotionBlurMax = 3.f;
			S.bOverride_SceneFringeIntensity = true; S.SceneFringeIntensity = 0.25f;
			if (UCarreraGameInstance::HayLluvia(this))
			{
				// cielo cubierto: colores lavados, tono frio y mas bloom de los focos en el agua
				S.ColorSaturation = FVector4(0.72f, 0.74f, 0.8f, 1.f);
				S.ColorContrast = FVector4(0.94f, 0.94f, 0.96f, 1.f);
				S.bOverride_ColorGain = true; S.ColorGain = FVector4(0.86f, 0.9f, 1.f, 1.f);
				S.BloomIntensity = 1.3f;
				S.VignetteIntensity = 0.55f;
			}
		}
	}
	if (UCarreraGameInstance::HayLluvia(this))
	{
		// niebla de lluvia: densa y gris, se traga el fondo
		bool bHayNiebla = false;
		for (TActorIterator<AExponentialHeightFog> It(GetWorld()); It; ++It)
		{
			if (UExponentialHeightFogComponent* N = It->GetComponent())
			{
				N->SetFogDensity(FMath::Max(N->FogDensity * 4.f, 0.035f));
				N->SetFogInscatteringColor(FLinearColor(0.32f, 0.35f, 0.4f));
				N->SetFogHeightFalloff(0.08f);
				bHayNiebla = true;
			}
		}
		if (!bHayNiebla)
		{
			if (AExponentialHeightFog* F = GetWorld()->SpawnActor<AExponentialHeightFog>())
			{
				F->GetComponent()->SetFogDensity(0.035f);
				F->GetComponent()->SetFogInscatteringColor(FLinearColor(0.32f, 0.35f, 0.4f));
				F->GetComponent()->SetFogHeightFalloff(0.08f);
			}
		}
	}
	CalcularVelocidades();
	Reproductor = GetWorld()->SpawnActor<AReproductorCarrera>();
	if (ATrazadoPista::ObtenerCarrilBoxes(GetWorld(), CarrilBoxes))
	{
		for (const FVector& P : CarrilBoxes)
		{
			CajaCarrilBoxes += P;
		}
		CajaCarrilBoxes = CajaCarrilBoxes.ExpandBy(FVector(800.f, 800.f, 5000.f));
		CrearMuroBoxes();
		DespejarCarrilBoxes();
	}
	ColocarSenalesFrenado();
	CrearSegundoJugador();
	CrearBots();
	CrearBoxesEquipos();

	if (NumeroCheckpoints == 0)
	{
		UE_LOG(LogCarreras, Warning, TEXT("No hay ACarreraCheckpoint en el mapa: la carrera no contara vueltas."));
	}
}

void ACarreraGameMode::CheckpointAlcanzado(ACarreraVehiculo* Vehiculo, ACarreraCheckpoint* Checkpoint)
{
	if (!Vehiculo || !Checkpoint || Vehiculo->bCarreraTerminada || NumeroCheckpoints == 0 || Vehiculo->bEnRepeticion)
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
	if (const AControladorBot* BotV = Cast<AControladorBot>(Vehiculo->GetController()))
	{
		UE_LOG(LogCarreras, Display, TEXT("VUELTA_BOT %s vuelta=%d habilidad=%.3f tiempo=%.3f"), *Vehiculo->NombrePiloto, Vehiculo->VueltaActual, BotV->Habilidad, TiempoVuelta);
	}

	if (Vehiculo->VueltaActual >= NumeroVueltas)
	{
		float Total = 0.f;
		for (const float T : Vehiculo->TiemposVuelta)
		{
			Total += T;
		}
		Vehiculo->bCarreraTerminada = true;
		OrdenLlegada.AddUnique(Vehiculo);
		if (!Vehiculo->EsBot())
		{
			ApuntarCampeonato(Vehiculo);
		}
		AlTerminarCarrera.Broadcast(Vehiculo, Total);
		return;
	}

	Vehiculo->VueltaActual++;
	Vehiculo->TiempoInicioVuelta = Ahora;
}

void ACarreraGameMode::ApuntarCampeonato(ACarreraVehiculo* Jugador)
{
	UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
	if (!GI || !GI->bCampeonatoActivo)
	{
		return;
	}
	if (GI->bSesionClasificacion)
	{
		GI->TerminarClasificacion(Jugador->MejorVuelta);
		return;
	}
	// los que no han llegado quedan en el orden en el que van en pista cuando cruza el jugador
	TArray<ACarreraVehiculo*> Orden;
	GetClasificacion(Orden);
	TArray<int32> Indices;
	for (const ACarreraVehiculo* C : Orden)
	{
		const int32 I = C->EsBot() ? C->IndicePiloto : 0;
		if (I >= 0) { Indices.AddUnique(I); }
	}
	GI->RegistrarCarrera(Indices);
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

void ACarreraGameMode::CrearBoxesEquipos()
{
	const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
	TArray<AZonaPits*> Previos;
	for (TActorIterator<AZonaPits> It(GetWorld()); It; ++It)
	{
		Previos.Add(*It);
	}
	const int32 N = CarrilBoxes.Num();
	if (Previos.Num() == 0 || N < 10 || !GI)
	{
		return;
	}
	const int32 Coches = FMath::Clamp(GI->GetNumeroBots() + GI->GetNumeroJugadores(), 1, 22);
	// distancia acumulada por el carril
	TArray<float> Arco;
	Arco.SetNum(N);
	Arco[0] = 0.f;
	for (int32 i = 1; i < N; ++i)
	{
		Arco[i] = Arco[i - 1] + FVector::Dist2D(CarrilBoxes[i - 1], CarrilBoxes[i]);
	}
	auto PuntoEnArco = [&](float S, FVector& OutPos, FVector& OutDir)
	{
		int32 i = 0;
		while (i < N - 2 && Arco[i + 1] < S) ++i;
		const float Tramo = FMath::Max(Arco[i + 1] - Arco[i], 1.f);
		OutPos = FMath::Lerp(CarrilBoxes[i], CarrilBoxes[i + 1], FMath::Clamp((S - Arco[i]) / Tramo, 0.f, 1.f));
		OutDir = (CarrilBoxes[i + 1] - CarrilBoxes[i]).GetSafeNormal2D();
	};
	// el box colocado en el mapa marca el centro de la fila
	int32 K = 0;
	float Mejor = TNumericLimits<float>::Max();
	for (int32 i = 0; i < N; ++i)
	{
		const float D = FVector::DistSquared2D(CarrilBoxes[i], Previos[0]->GetActorLocation());
		if (D < Mejor) { Mejor = D; K = i; }
	}
	const float Paso = 1700.f;
	const float Margen = 3500.f;   // ni en la entrada ni en la salida del carril
	TArray<float> Sitios;
	for (int32 j = 0; Sitios.Num() < Coches && j < 80; ++j)
	{
		const int32 Desp = (j % 2 == 0) ? j / 2 : -(j / 2 + 1);
		const float S = Arco[K] + Desp * Paso;
		if (S > Margen && S < Arco[N - 1] - Margen)
		{
			Sitios.Add(S);
		}
	}
	if (Sitios.Num() < 2)
	{
		return;
	}
	// sitio libre a cada lado del carril (para sacar los boxes de la via de paso si cabe)
	FCollisionObjectQueryParams Tipos;
	Tipos.AddObjectTypesToQuery(ECC_WorldStatic);
	Tipos.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Q(TEXT("BoxesEquipos"), false);
	for (AZonaPits* P : Previos) Q.AddIgnoredActor(P);
	float LibreMin[2] = { 1500.f, 1500.f };
	for (float S : Sitios)
	{
		for (float d = -600.f; d <= 600.f; d += 600.f)
		{
			FVector Pos, Dir;
			PuntoEnArco(S + d, Pos, Dir);
			const FVector Der(-Dir.Y, Dir.X, 0.f);
			for (int32 Lado = 0; Lado < 2; ++Lado)
			{
				const FVector Ini = Pos + FVector(0.f, 0.f, 90.f);
				FHitResult Hit;
				const float L = GetWorld()->LineTraceSingleByObjectType(Hit, Ini, Ini + Der * (Lado == 0 ? 1500.f : -1500.f), Tipos, Q) ? Hit.Distance : 1500.f;
				LibreMin[Lado] = FMath::Min(LibreMin[Lado], L);
			}
		}
	}
	const int32 LadoBueno = LibreMin[0] >= LibreMin[1] ? 0 : 1;
	float Lateral = FMath::Min(LibreMin[LadoBueno] - 480.f, 650.f);
	Lateral = Lateral < 350.f ? 0.f : Lateral * (LadoBueno == 0 ? 1.f : -1.f);
	UE_LOG(LogCarreras, Display, TEXT("Boxes por coche: %d sitios, libre der=%.0f izq=%.0f, desplazados %.0f cm"), Sitios.Num(), LibreMin[0], LibreMin[1], Lateral);

	for (AZonaPits* P : Previos)
	{
		P->Destroy();
	}
	Sitios.Sort();
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	for (float S : Sitios)
	{
		FVector Pos, Dir;
		PuntoEnArco(S, Pos, Dir);
		const FVector Der(-Dir.Y, Dir.X, 0.f);
		if (AZonaPits* Box = GetWorld()->SpawnActor<AZonaPits>(Pos + Der * Lateral + FVector(0.f, 0.f, 100.f), Dir.Rotation(), SP))
		{
			Box->SetTamano(1300.f, 720.f);
			Box->SetLibre();
			BoxesEquipos.Add(Box);
		}
	}
	// los mas cercanos al box original quedan para los jugadores
	BoxesEquipos.Sort([&](const AZonaPits& A, const AZonaPits& B)
	{
		return FVector::DistSquared2D(A.GetActorLocation(), CarrilBoxes[K]) < FVector::DistSquared2D(B.GetActorLocation(), CarrilBoxes[K]);
	});
	BoxesReservadosJugadores = FMath::Min(GI->GetNumeroJugadores(), BoxesEquipos.Num() - 1);
}

AZonaPits* ACarreraGameMode::GetBoxDe(const ACarreraVehiculo* V)
{
	if (!V)
	{
		return nullptr;
	}
	if (BoxesEquipos.Num() == 0)
	{
		// box unico (colocado a mano o por ColocarBoxes): para todos
		return TActorIterator<AZonaPits>(GetWorld()) ? *TActorIterator<AZonaPits>(GetWorld()) : nullptr;
	}
	for (AZonaPits* B : BoxesEquipos)
	{
		if (B && B->GetDueno() == V)
		{
			return B;
		}
	}
	const bool bJugador = !V->EsBot();
	const FEscuderia E = Escuderias::De(V->GetClass()->GetName());
	// compañero ya colocado: el box libre mas cercano al suyo
	AZonaPits* Elegido = nullptr;
	if (!bJugador)
	{
		for (AZonaPits* B : BoxesEquipos)
		{
			if (B && B->GetDueno() && B->GetDueno()->EsBot() && B->GetDueno()->GetClass() == V->GetClass())
			{
				float MejorD = TNumericLimits<float>::Max();
				for (int32 i = BoxesReservadosJugadores; i < BoxesEquipos.Num(); ++i)
				{
					AZonaPits* L = BoxesEquipos[i];
					const float D = L && !L->GetDueno() ? FVector::DistSquared2D(L->GetActorLocation(), B->GetActorLocation()) : TNumericLimits<float>::Max();
					if (D < MejorD) { MejorD = D; Elegido = L; }
				}
				break;
			}
		}
	}
	for (int32 Pasada = 0; Pasada < 2 && !Elegido; ++Pasada)
	{
		for (int32 i = 0; i < BoxesEquipos.Num() && !Elegido; ++i)
		{
			const bool bReservado = i < BoxesReservadosJugadores;
			if (BoxesEquipos[i] && !BoxesEquipos[i]->GetDueno() && (Pasada == 1 || bReservado == bJugador))
			{
				Elegido = BoxesEquipos[i];
			}
		}
	}
	if (!Elegido)
	{
		return nullptr;
	}
	if (bJugador)
	{
		const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance());
		int32 Num = 1;
		if (const APlayerController* PC = Cast<APlayerController>(V->GetController()))
		{
			Num = PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetLocalPlayerIndex() + 1 : 1;
		}
		Elegido->SetDueno(V, (GI && GI->GetNumeroJugadores() > 1) ? FString::Printf(TEXT("J%d"), Num) : FString(TEXT("TU BOX")), FLinearColor(0.1f, 0.85f, 1.f));
	}
	else
	{
		Elegido->SetDueno(V, FString(E.Codigo), Escuderias::Acento(E));
	}
	return Elegido;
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

bool ACarreraGameMode::GetGuiaFrenada(const ACarreraVehiculo* Vehiculo, float& OutDistFreno, float& OutVelCurvaKmh, float& OutExceso) const
{
	const int32 N = Trazado.Num();
	if (!Vehiculo || N < 10 || VelocidadTrazado.Num() != N)
	{
		return false;
	}
	const int32 Aqui = PuntoMasCercano(Trazado, Vehiculo->GetActorLocation());
	const FVector Dir = (Trazado[(Aqui + 1) % N] - Trazado[(Aqui - 1 + N) % N]).GetSafeNormal2D();
	if (FVector::DotProduct(Dir, Vehiculo->GetActorForwardVector()) < 0.3f)
	{
		return false;
	}
	// el perfil ya lleva las frenadas (se calcula hacia atras desde cada curva): el punto de frenada es
	// el primero por delante donde la velocidad recomendada baja de la que llevas
	const float Vel = Vehiculo->GetVelocidadKmh() / 0.036f;
	OutExceso = Vel / FMath::Max(VelocidadTrazado[Aqui], 1.f);
	OutDistFreno = -1.f;
	float Minima = VelocidadTrazado[Aqui];
	float S = 0.f;
	for (int32 k = 1; k < N; ++k)
	{
		const int32 i = (Aqui + k) % N;
		S += FVector::Dist2D(Trazado[(i - 1 + N) % N], Trazado[i]);
		if (OutDistFreno < 0.f && VelocidadTrazado[i] < Vel * 0.97f)
		{
			OutDistFreno = S;
		}
		Minima = FMath::Min(Minima, VelocidadTrazado[i]);
		if ((OutDistFreno >= 0.f && S > OutDistFreno + 12000.f) || S > 40000.f)
		{
			break;
		}
	}
	OutVelCurvaKmh = Minima * 0.036f;
	return true;
}

// El modelo del circuito trae barreras y objetos sueltos encima del carril de boxes (p. ej. la cuna de
// chevrones de la entrada) que impiden pasar: se quitan los objetos pequenos que tocan la linea central.
void ACarreraGameMode::DespejarCarrilBoxes()
{
	UWorld* W = GetWorld();
	TSet<UPrimitiveComponent*> Quitados;
	FCollisionObjectQueryParams Tipos;
	Tipos.AddObjectTypesToQuery(ECC_WorldStatic);
	Tipos.AddObjectTypesToQuery(ECC_WorldDynamic);
	if (FParse::Param(FCommandLine::Get(), TEXT("DepurarCuna")))
	{
		TArray<FOverlapResult> Res;
		W->OverlapMultiByObjectType(Res, FVector(62300.f, 14350.f, 1080.f), FQuat::Identity, Tipos, FCollisionShape::MakeSphere(500.f));
		for (const FOverlapResult& R : Res)
		{
			if (UPrimitiveComponent* C = R.GetComponent())
			{
				UE_LOG(LogCarreras, Display, TEXT("CUNA %s.%s %s ext %s veh=%d"), C->GetOwner() ? *C->GetOwner()->GetName() : TEXT("-"), *C->GetName(),
					*C->Bounds.Origin.ToString(), *C->Bounds.BoxExtent.ToString(), int32(C->GetCollisionResponseToChannel(ECC_Vehicle)));
			}
		}
	}
	for (int32 i = 0; i + 1 < CarrilBoxes.Num(); ++i)
	{
		const FVector A = CarrilBoxes[i], B = CarrilBoxes[i + 1];
		const int32 Pasos = FMath::Max(1, FMath::CeilToInt(FVector::Dist2D(A, B) / 150.f));
		for (int32 k = 0; k < Pasos; ++k)
		{
			const FVector P = FMath::Lerp(A, B, float(k) / Pasos);
			TArray<FOverlapResult> Res;
			W->OverlapMultiByObjectType(Res, P + FVector(0.f, 0.f, 90.f), FQuat::Identity, Tipos, FCollisionShape::MakeSphere(160.f));
			for (const FOverlapResult& R : Res)
			{
				UPrimitiveComponent* C = R.GetComponent();
				if (!C || Quitados.Contains(C) || C->GetOwner() == nullptr || C->GetOwner()->IsA<APawn>() || C->GetOwner()->IsA<AZonaPits>()
					|| C->GetCollisionResponseToChannel(ECC_Vehicle) != ECR_Block)
				{
					continue;
				}
				const FBoxSphereBounds Bo = C->Bounds;
				// solo objetos sueltos: ni el suelo/pista (enormes) ni bordillos planos
				if (Bo.BoxExtent.X > 2500.f || Bo.BoxExtent.Y > 2500.f || Bo.BoxExtent.Z < 30.f)
				{
					continue;
				}
				Quitados.Add(C);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetVisibility(false, true);
				UE_LOG(LogCarreras, Display, TEXT("Carril de boxes: quitado %s.%s en %s (ext %s)"), *C->GetOwner()->GetName(), *C->GetName(),
					*Bo.Origin.ToString(), *Bo.BoxExtent.ToString());
			}
		}
	}
}

// ---------------------------------------------------------------- banderas amarillas y safety car

namespace
{
	constexpr float DuracionAmarilla = 12.f;
	constexpr float DuracionSC = 50.f;            // segundos con el safety car liderando
	constexpr float DuracionEntrada = 7.f;        // "entra en boxes esta vuelta": luces apagadas y se va
	constexpr float HuecoSC = 3200.f;             // cm entre el safety car y el lider
	constexpr float HuecoCoches = 2600.f;         // cm entre coches en fila
}

int32 ACarreraGameMode::IndiceTrazadoPorDistancia(float D) const
{
	const int32 N = DistanciaTrazado.Num();
	if (N == 0 || LargoVuelta <= 0.f)
	{
		return 0;
	}
	D = FMath::Fmod(D + DistanciaMeta + 4.f * LargoVuelta, LargoVuelta);
	int32 Lo = 0, Hi = N - 1;
	while (Hi - Lo > 1)
	{
		const int32 Mid = (Lo + Hi) / 2;
		(DistanciaTrazado[Mid] <= D ? Lo : Hi) = Mid;
	}
	return Lo;
}

void ACarreraGameMode::RegistrarIncidente(ACarreraVehiculo* V)
{
	if (!V || !bSalidaDada || V->bCarreraTerminada || V->VueltaActual < 1 || V->bEnRepeticion || Trazado.Num() < 10)
	{
		return;
	}
	const float D = DistanciaTrazado[PuntoTrazadoCercano(V->GetActorLocation())];
	Amarillas.Add({ D, static_cast<float>(GetWorld()->GetTimeSeconds()) + DuracionAmarilla });
	UE_LOG(LogCarreras, Display, TEXT("BANDERA amarilla por %s en %.0f m"), *V->GetName(), D / 100.f);
	// un incidente puede traer el safety car (como mucho dos por carrera y no en la ultima vuelta)
	ACarreraVehiculo* Lider = nullptr;
	TArray<ACarreraVehiculo*> Orden;
	GetClasificacion(Orden);
	Lider = Orden.Num() > 0 ? Orden[0] : nullptr;
	const bool bQuedan = Lider && Lider->VueltaActual < NumeroVueltas;
	if (EstadoSC == 0 && DesplegarEn < 0.f && SafetyCarsUsados < 2 && bQuedan && GetWorld()->GetTimeSeconds() - TiempoSalida > 20.f
		&& FMath::FRand() < 0.4f)
	{
		DesplegarEn = GetWorld()->GetTimeSeconds() + 2.5f;
	}
}

void ACarreraGameMode::DesplegarSafetyCar()
{
	TArray<ACarreraVehiculo*> Orden;
	GetClasificacion(Orden);
	if (EstadoSC != 0 || Orden.Num() == 0 || Trazado.Num() < 10)
	{
		return;
	}
	++SafetyCarsUsados;
	EstadoSC = 1;
	FinEstadoSC = GetWorld()->GetTimeSeconds() + DuracionSC;
	// sale unos 250 m por delante del lider
	ProgresoSC = GetProgreso(Orden[0]) + 25000.f;
	VelocidadSC = 4000.f;
	if (!SafetyCar)
	{
		SafetyCar = GetWorld()->SpawnActor<ASafetyCar>();
	}
	SafetyCar->SetActorHiddenInGame(false);
	SafetyCar->SetLuces(true);
	UE_LOG(LogCarreras, Display, TEXT("BANDERA safety car desplegado"));
}

float ACarreraGameMode::GetLimiteSafetyCarKmh(const ACarreraVehiculo* V) const
{
	const float* L = LimitesSC.Find(V);
	return L ? *L : 0.f;
}

bool ACarreraGameMode::HayAmarilla(const ACarreraVehiculo* V, float* OutDistancia) const
{
	if (!V || Amarillas.Num() == 0 || Trazado.Num() < 10)
	{
		return false;
	}
	const float Aqui = DistanciaTrazado[PuntoTrazadoCercano(V->GetActorLocation())];
	for (const FAmarilla& A : Amarillas)
	{
		float Delante = A.Distancia - Aqui;
		if (Delante < -LargoVuelta * 0.5f) { Delante += LargoVuelta; }
		if (Delante > LargoVuelta * 0.5f) { Delante -= LargoVuelta; }
		// desde 350 m antes hasta 80 m despues del incidente
		if (Delante > -8000.f && Delante < 35000.f)
		{
			if (OutDistancia) { *OutDistancia = FMath::Max(0.f, Delante / 100.f); }
			return true;
		}
	}
	return false;
}

void ACarreraGameMode::ActualizarBanderas(float Dt)
{
	UWorld* W = GetWorld();
	const float Ahora = W->GetTimeSeconds();
	Amarillas.RemoveAll([Ahora](const FAmarilla& A) { return A.Fin < Ahora; });
	LimitesSC.Reset();
	if (!bSalidaDada || Trazado.Num() < 10 || LargoVuelta <= 0.f)
	{
		return;
	}

	// Pruebas: -SafetyCarEn=T despliega el safety car a los T s; -AmarillaEn=T provoca un incidente del primer bot
	static float TSC = [] { float T = -1.f; FParse::Value(FCommandLine::Get(), TEXT("SafetyCarEn="), T); return T; }();
	if (TSC > 0.f && Ahora > TSC) { TSC = -1.f; DesplegarSafetyCar(); }
	static float TAm = [] { float T = -1.f; FParse::Value(FCommandLine::Get(), TEXT("AmarillaEn="), T); return T; }();
	if (TAm > 0.f && Ahora > TAm)
	{
		TAm = -1.f;
		for (TActorIterator<ACarreraVehiculo> It(W); It; ++It) { if (It->EsBot()) { RegistrarIncidente(*It); break; } }
	}
	if (DesplegarEn > 0.f && Ahora >= DesplegarEn)
	{
		DesplegarEn = -1.f;
		DesplegarSafetyCar();
	}

	// coches parados en pista: amarilla en su sitio mientras sigan ahi
	for (TActorIterator<ACarreraVehiculo> It(W); It; ++It)
	{
		ACarreraVehiculo* V = *It;
		const ACocheF1* F1 = Cast<ACocheF1>(V);
		const bool bCuenta = V->VueltaActual >= 1 && !V->bCarreraTerminada && !V->bEnRepeticion && !(F1 && F1->IsEnParada())
			&& !EstaEnCarrilBoxes(V->GetActorLocation());
		float& T = TiempoParado.FindOrAdd(V);
		T = (bCuenta && V->GetVelocidadKmh() < 15.f) ? T + Dt : 0.f;
		if (T > 1.5f)
		{
			const float D = DistanciaTrazado[PuntoTrazadoCercano(V->GetActorLocation())];
			FAmarilla* Ya = Amarillas.FindByPredicate([D](const FAmarilla& A) { return FMath::Abs(A.Distancia - D) < 5000.f; });
			if (Ya) { Ya->Fin = FMath::Max(Ya->Fin, Ahora + 6.f); }
			else { Amarillas.Add({ D, Ahora + 6.f }); }
		}
	}

	// ---- safety car
	if (EstadoSC == 0)
	{
		return;
	}
	if (EstadoSC == 3)
	{
		if (Ahora > FinEstadoSC) { EstadoSC = 0; }
		return;
	}
	if (Ahora > FinEstadoSC)
	{
		if (EstadoSC == 1)
		{
			EstadoSC = 2;
			FinEstadoSC = Ahora + DuracionEntrada;
			if (SafetyCar) { SafetyCar->SetLuces(false); }
		}
		else
		{
			// bandera verde: el safety car desaparece (entra en boxes) y se puede volver a correr
			EstadoSC = 3;
			FinEstadoSC = Ahora + 3.f;
			if (SafetyCar) { SafetyCar->SetActorHiddenInGame(true); }
			UE_LOG(LogCarreras, Display, TEXT("BANDERA verde"));
			return;
		}
	}
	// el safety car avanza por el trazado: ~160 km/h, mas despacio en las curvas lentas; al irse, acelera
	const int32 I = IndiceTrazadoPorDistancia(ProgresoSC);
	const float Ritmo = EstadoSC == 2 ? 6500.f : 4400.f;
	const float VelCurva = VelocidadTrazado.IsValidIndex(I) ? VelocidadTrazado[(I + 2) % VelocidadTrazado.Num()] * 0.72f : Ritmo;
	VelocidadSC = FMath::FInterpTo(VelocidadSC, FMath::Min(Ritmo, VelCurva), Dt, 1.5f);
	ProgresoSC += VelocidadSC * Dt;
	if (SafetyCar)
	{
		const int32 N = Trazado.Num();
		const int32 J = (I + 1) % N;
		const float D0 = DistanciaTrazado[I];
		float D1 = DistanciaTrazado[J];
		if (D1 < D0) { D1 += LargoVuelta; }
		const float Aqui = FMath::Fmod(ProgresoSC + DistanciaMeta + 4.f * LargoVuelta, LargoVuelta);
		const float Alfa = FMath::Clamp((Aqui - D0) / FMath::Max(D1 - D0, 1.f), 0.f, 1.f);
		FVector Pos = FMath::Lerp(Trazado[I], Trazado[J], Alfa);
		const FVector Dir = (Trazado[(I + 3) % N] - Trazado[(I - 2 + N) % N]).GetSafeNormal();
		FHitResult Hit;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(SafetyCar), false, SafetyCar);
		if (W->LineTraceSingleByChannel(Hit, Pos + FVector(0.f, 0.f, 400.f), Pos - FVector(0.f, 0.f, 600.f), ECC_Visibility, Q))
		{
			Pos.Z = Hit.ImpactPoint.Z;
		}
		const FRotator Rot = Dir.Rotation();
		SafetyCar->SetActorLocationAndRotation(Pos, FRotator(Rot.Pitch, Rot.Yaw, 0.f));
	}
	if (EstadoSC != 1)
	{
		return;
	}
	// el peloton en fila india detras: cada coche puede ir a la velocidad del de delante, mas si esta lejos
	TArray<ACarreraVehiculo*> Orden;
	GetClasificacion(Orden);
	float ProgDelante = ProgresoSC;
	float VelDelante = VelocidadSC;
	float Hueco = HuecoSC;
	for (ACarreraVehiculo* V : Orden)
	{
		if (V->bCarreraTerminada || EstaEnCarrilBoxes(V->GetActorLocation()))
		{
			continue;
		}
		const float P = GetProgreso(V);
		const float Gap = ProgDelante - P;
		const float Limite = FMath::Clamp(VelDelante + FMath::Clamp((Gap - Hueco) * 1.1f, -2500.f, 3500.f), 500.f, 7000.f);
		LimitesSC.Add(V, Limite * 0.036f);
		ProgDelante = P;
		VelDelante = FMath::Max(0.f, FVector::DotProduct(V->GetVelocity(), V->GetActorForwardVector()));
		Hueco = HuecoCoches;
	}
}
