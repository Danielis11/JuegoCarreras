#include "Vehiculos/CarreraVehiculo.h"
#include "Core/AjustesJuego.h"
#include "Core/Medidor.h"
#include "Carrera/CarreraGameMode.h"
#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CarreraRuedas.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Components/SpotLightComponent.h"
#include "Materials/MaterialInterface.h"
#include "Mundo/CicloDia.h"
#include "Engine/SkinnedAsset.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "Misc/CommandLine.h"

void ACarreraVehiculo::ConfigurarDireccionSegunVelocidad(UChaosWheeledVehicleMovementComponent* Mov)
{
	// Cuanto gira el volante segun la velocidad (eje X en millas/h): a fondo gira poco y no se descontrola
	FRichCurve* Curva = Mov->SteeringSetup.SteeringCurve.GetRichCurve();
	Curva->Reset();
	Curva->AddKey(0.f, 1.f);
	Curva->AddKey(20.f, 0.85f);
	Curva->AddKey(50.f, 0.55f);
	Curva->AddKey(80.f, 0.38f);
	Curva->AddKey(120.f, 0.3f);
}

ACarreraVehiculo::ACarreraVehiculo()
{
	PrimaryActorTick.bCanEverTick = true;

	// Si la salida roza algo (muro, pancarta...), se recoloca un poco pero el coche aparece siempre;
	// si no, la carrera empezaria sin coche y con la camara parada en la salida.
	SpawnCollisionHandlingMethod = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	GetMesh()->SetSimulatePhysics(true);
	// Deteccion continua de colisiones: a mas de 150 km/h el coche avanza casi 1 m por paso de fisica
	// y sin esto atraviesa los muros finos de los circuitos (vallas, guardarrailes, muros invisibles).
	GetMesh()->BodyInstance.bUseCCD = true;
	GetMesh()->SetCollisionProfileName(FName("Vehicle"));
	GetMesh()->SetGenerateOverlapEvents(true); // necesario para los checkpoints

	BrazoCamara = CreateDefaultSubobject<USpringArmComponent>(TEXT("BrazoCamara"));
	BrazoCamara->SetupAttachment(GetMesh());
	BrazoCamara->TargetArmLength = 650.f;
	BrazoCamara->SocketOffset = FVector(0.f, 0.f, 150.f);
	BrazoCamara->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));
	BrazoCamara->bDoCollisionTest = false;
	BrazoCamara->bInheritPitch = false;
	BrazoCamara->bInheritRoll = false;
	BrazoCamara->bEnableCameraLag = true;
	BrazoCamara->bEnableCameraRotationLag = true;
	BrazoCamara->CameraLagSpeed = 8.f;
	BrazoCamara->CameraRotationLagSpeed = 6.f;

	Camara = CreateDefaultSubobject<UCameraComponent>(TEXT("Camara"));
	Camara->SetupAttachment(BrazoCamara);
	Camara->FieldOfView = 90.f;

	CamaraInterior = CreateDefaultSubobject<UCameraComponent>(TEXT("CamaraInterior"));
	CamaraInterior->SetupAttachment(GetMesh());
	CamaraInterior->SetAutoActivate(false);
	CamaraInterior->bConstrainAspectRatio = false;

	// Retrovisor: camara mirando hacia atras que pinta en una textura (solo se activa en los coches de jugadores)
	Retrovisor = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Retrovisor"));
	Retrovisor->SetupAttachment(GetMesh());
	Retrovisor->bCaptureEveryFrame = false;
	Retrovisor->bCaptureOnMovement = false;
	Retrovisor->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Retrovisor->FOVAngle = 70.f;
	Retrovisor->MaxViewDistanceOverride = 30000.f;
	Retrovisor->LODDistanceFactor = 2.f;
	// la imagen es pequena: sin lo mas caro del render
	Retrovisor->ShowFlags.SetDynamicShadows(false);
	Retrovisor->ShowFlags.SetMotionBlur(false);
	Retrovisor->ShowFlags.SetAmbientOcclusion(false);
	Retrovisor->ShowFlags.SetScreenSpaceReflections(false);
	Retrovisor->ShowFlags.SetVolumetricFog(false);
	Retrovisor->ShowFlags.SetAntiAliasing(false);
	Retrovisor->ShowFlags.SetParticles(false);

	auto CrearFaro = [this](const TCHAR* Nombre, float Lado)
	{
		USpotLightComponent* Faro = CreateDefaultSubobject<USpotLightComponent>(Nombre);
		Faro->SetupAttachment(GetMesh());
		Faro->SetRelativeLocation(FVector(220.f, 65.f * Lado, 70.f));
		Faro->SetRelativeRotation(FRotator(-6.f, 0.f, 0.f));
		Faro->SetIntensityUnits(ELightUnits::Candelas);
		Faro->SetIntensity(0.f);
		Faro->SetAttenuationRadius(5000.f);
		Faro->SetInnerConeAngle(12.f);
		Faro->SetOuterConeAngle(32.f);
		Faro->SetLightColor(FLinearColor(1.f, 0.95f, 0.85f));
		Faro->SetCastShadows(false);
		return Faro;
	};
	FaroIzquierdo = CrearFaro(TEXT("FaroIzquierdo"), -1.f);
	FaroDerecho = CrearFaro(TEXT("FaroDerecho"), 1.f);

	UChaosWheeledVehicleMovementComponent* Mov = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());

	// Nombres de hueso del SportsCar del Vehicle Feature Pack. Cambialos en el Blueprint si tu coche usa otros.
	Mov->WheelSetups.SetNum(4);
	Mov->WheelSetups[0].WheelClass = UCarreraRuedaDelantera::StaticClass();
	Mov->WheelSetups[0].BoneName = FName("Phys_Wheel_FL");
	Mov->WheelSetups[1].WheelClass = UCarreraRuedaDelantera::StaticClass();
	Mov->WheelSetups[1].BoneName = FName("Phys_Wheel_FR");
	Mov->WheelSetups[2].WheelClass = UCarreraRuedaTrasera::StaticClass();
	Mov->WheelSetups[2].BoneName = FName("Phys_Wheel_BL");
	Mov->WheelSetups[3].WheelClass = UCarreraRuedaTrasera::StaticClass();
	Mov->WheelSetups[3].BoneName = FName("Phys_Wheel_BR");

	Mov->ChassisHeight = 144.f;
	// Mas resistencia al aire = menos velocidad punta; mas carga aerodinamica = mas agarre en curva
	Mov->DragCoefficient = 0.45f;
	Mov->bLegacyWheelFrictionPosition = true;
	Mov->DownforceCoefficient = 0.6f;

	// Potencia moderada (antes 750 / 7000 rpm): acelera bien pero sin salir disparado
	Mov->EngineSetup.MaxTorque = 520.f;
	Mov->EngineSetup.MaxRPM = 6500.f;
	Mov->EngineSetup.EngineIdleRPM = 900.f;
	Mov->EngineSetup.EngineBrakeEffect = 0.2f;
	Mov->EngineSetup.EngineRevUpMOI = 5.f;
	Mov->EngineSetup.EngineRevDownRate = 600.f;
	Mov->EngineSetup.TorqueCurve.GetRichCurve()->Reset();
	Mov->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(0.f, 400.f);
	Mov->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(1890.f, 500.f);
	Mov->EngineSetup.TorqueCurve.GetRichCurve()->AddKey(5730.f, 400.f);

	// Sin "marcha atras como freno" de Chaos: en UE 5.3 mete la reversa al tocar el freno a cualquier velocidad
	// (freno siempre al 100 %) y al volver a acelerar pone 1.a aunque se vaya a 200 km/h: tirones en cada frenada.
	// La marcha atras la gestiona ActualizarMarchaAtras(), solo con el coche casi parado.
	Mov->bReverseAsBrake = false;
	Mov->TransmissionSetup.bUseAutomaticGears = true;
	Mov->TransmissionSetup.bUseAutoReverse = false;
	Mov->TransmissionSetup.FinalRatio = 2.81f;
	Mov->TransmissionSetup.ChangeUpRPM = 6000.f;
	Mov->TransmissionSetup.ChangeDownRPM = 2000.f;
	Mov->TransmissionSetup.GearChangeTime = 0.2f;
	Mov->TransmissionSetup.TransmissionEfficiency = 0.9f;
	Mov->TransmissionSetup.ForwardGearRatios = { 4.25f, 2.52f, 1.66f, 1.22f, 1.0f };
	Mov->TransmissionSetup.ReverseGearRatios = { 4.04f };

	Mov->SteeringSetup.SteeringType = ESteeringType::Ackermann;
	Mov->SteeringSetup.AngleRatio = 0.7f;
	ConfigurarDireccionSegunVelocidad(Mov);

	// El volante gira de forma progresiva aunque se use teclado
	Mov->SteeringInputRate.RiseRate = 3.f;
	Mov->SteeringInputRate.FallRate = 6.f;

	Mov->DifferentialSetup.DifferentialType = EVehicleDifferential::RearWheelDrive;
}

void ACarreraVehiculo::BeginPlay()
{
	Super::BeginPlay();

	UltimoCheckpoint = GetActorTransform();
	bTieneCheckpoint = true;

	// CCD en cada cuerpo del asset de fisica: el de la malla esqueletica no se copia a los cuerpos,
	// y sin el un coche rapido (F1 a 150+ km/h) atraviesa los muros finos de un paso de fisica a otro
	for (FBodyInstance* Cuerpo : GetMesh()->Bodies)
	{
		if (Cuerpo)
		{
			Cuerpo->SetUseCCD(true);
		}
	}
}

void ACarreraVehiculo::Tick(float DeltaSeconds)
{
	Medidor::FTramo TramoMedidor(Medidor::Coches);
	Super::Tick(DeltaSeconds);
	if (bEnRepeticion)
	{
		return;
	}

	if (!bEsBot && IsLocallyControlled())
	{
		ActualizarCamara(DeltaSeconds);
		ActualizarAyudaFrenada();
		if (bCambioManual)
		{
			ActualizarCambioManual();
		}
	}
	if (!bCambioManual)
	{
		ActualizarMarchaAtras();
	}

	// Red de seguridad: si el coche se sale del mapa y cae, vuelve al ultimo checkpoint.
	// La altura de referencia es la de la pista en ese punto (el trazado), no la del checkpoint: en circuitos con
	// mucho desnivel (Spa baja ~100 m de Les Combes a Stavelot) el coche quedaba 30 m por debajo del ultimo
	// checkpoint sin haberse salido y volvia atras una y otra vez.
	if (bTieneCheckpoint)
	{
		const FVector Pos = GetActorLocation();
		float SueloZ = UltimoCheckpoint.GetLocation().Z;
		float Margen = 3000.f;
		if (const ACarreraGameMode* GMs = GetWorld()->GetAuthGameMode<ACarreraGameMode>())
		{
			const TArray<FVector>& T = GMs->GetTrazado();
			if (T.Num() > 10)
			{
				IndiceSuelo = GMs->PuntoTrazadoCercano(Pos, IndiceSuelo);
				if (FVector::DistSquared2D(T[IndiceSuelo], Pos) < FMath::Square(6000.f))
				{
					SueloZ = T[IndiceSuelo].Z;
					Margen = 2000.f;
				}
			}
		}
		if (Pos.Z < SueloZ - Margen)
		{
			UE_LOG(LogTemp, Warning, TEXT("Caida: %s z=%.0f suelo=%.0f checkpoint=%.0f"), *GetName(), Pos.Z, SueloZ, UltimoCheckpoint.GetLocation().Z);
			VolverAlCheckpoint();
		}
	}

	// Faros: se encienden de noche (lo revisa una vez por segundo)
	if (UWorld* W = GetWorld())
	{
		if (W->GetTimeSeconds() >= ProximaRevisionCiclo)
		{
			ProximaRevisionCiclo = W->GetTimeSeconds() + 1.f;
			if (!CicloDia.IsValid())
			{
				CicloDia = ACicloDia::Buscar(W);
			}
			const bool bNoche = CicloDia.IsValid() && CicloDia->EsDeNoche();
			if (bNoche != bFarosEncendidos)
			{
				SetFaros(bNoche);
			}
		}
	}
}

void ACarreraVehiculo::SetFaros(bool bEncendidos)
{
	bFarosEncendidos = bEncendidos;
	const float I = bEncendidos ? IntensidadFaros : 0.f;
	FaroIzquierdo->SetIntensity(I);
	FaroDerecho->SetIntensity(I);
}

void ACarreraVehiculo::AplicarPintura(UMaterialInterface* Pintura)
{
	if (Pintura && IndiceMaterialCarroceria != INDEX_NONE && IndiceMaterialCarroceria < GetMesh()->GetNumMaterials())
	{
		GetMesh()->SetMaterial(IndiceMaterialCarroceria, Pintura);
	}
}

void ACarreraVehiculo::SetPuedeConducir(bool bPuede)
{
	bPuedeConducir = bPuede;
	GetVehicleMovementComponent()->SetHandbrakeInput(!bPuede);
	if (!bPuede)
	{
		GetVehicleMovementComponent()->SetThrottleInput(0.f);
	}
}

void ACarreraVehiculo::PrepararParaExhibicion()
{
	GetMesh()->SetSimulatePhysics(false);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetVehicleMovementComponent()->Deactivate();
	SetActorTickEnabled(false);
}

// ---------------------------------------------------------------- Entrada

void ACarreraVehiculo::CrearEntradaPorDefecto()
{
	auto CrearAccion = [this](const TCHAR* Nombre, EInputActionValueType Tipo)
	{
		UInputAction* Accion = NewObject<UInputAction>(this, Nombre);
		Accion->ValueType = Tipo;
		return Accion;
	};

	if (!AccionAcelerar)  { AccionAcelerar  = CrearAccion(TEXT("IA_Acelerar"),  EInputActionValueType::Axis1D); }
	if (!AccionFrenar)    { AccionFrenar    = CrearAccion(TEXT("IA_Frenar"),    EInputActionValueType::Axis1D); }
	if (!AccionDireccion) { AccionDireccion = CrearAccion(TEXT("IA_Direccion"), EInputActionValueType::Axis1D); }
	if (!AccionFrenoMano) { AccionFrenoMano = CrearAccion(TEXT("IA_FrenoMano"), EInputActionValueType::Boolean); }
	if (!AccionReiniciar) { AccionReiniciar = CrearAccion(TEXT("IA_Reiniciar"), EInputActionValueType::Boolean); }
	if (!AccionCamara)    { AccionCamara    = CrearAccion(TEXT("IA_Camara"),    EInputActionValueType::Boolean); }
	if (!AccionDRS)       { AccionDRS       = CrearAccion(TEXT("IA_DRS"),       EInputActionValueType::Boolean); }
	if (!AccionNeumaticoBlando) { AccionNeumaticoBlando = CrearAccion(TEXT("IA_NeumaticoBlando"), EInputActionValueType::Boolean); }
	if (!AccionNeumaticoMedio)  { AccionNeumaticoMedio  = CrearAccion(TEXT("IA_NeumaticoMedio"),  EInputActionValueType::Boolean); }
	if (!AccionNeumaticoDuro)   { AccionNeumaticoDuro   = CrearAccion(TEXT("IA_NeumaticoDuro"),   EInputActionValueType::Boolean); }
	if (!AccionNeumaticoIntermedio) { AccionNeumaticoIntermedio = CrearAccion(TEXT("IA_NeumaticoIntermedio"), EInputActionValueType::Boolean); }
	if (!AccionNeumaticoLluvia) { AccionNeumaticoLluvia = CrearAccion(TEXT("IA_NeumaticoLluvia"), EInputActionValueType::Boolean); }
	if (!AccionSubirMarcha)  { AccionSubirMarcha  = CrearAccion(TEXT("IA_SubirMarcha"),  EInputActionValueType::Boolean); }
	if (!AccionBajarMarcha)  { AccionBajarMarcha  = CrearAccion(TEXT("IA_BajarMarcha"),  EInputActionValueType::Boolean); }
	if (!AccionCambioManual) { AccionCambioManual = CrearAccion(TEXT("IA_CambioManual"), EInputActionValueType::Boolean); }
	if (!AccionRetrovisor)   { AccionRetrovisor   = CrearAccion(TEXT("IA_Retrovisor"),   EInputActionValueType::Boolean); }
	if (!AccionCamaraAtras)  { AccionCamaraAtras  = CrearAccion(TEXT("IA_CamaraAtras"),  EInputActionValueType::Boolean); }
	if (!AccionMirarAtras)   { AccionMirarAtras   = CrearAccion(TEXT("IA_MirarAtras"),   EInputActionValueType::Boolean); }

	if (!ContextoEntrada)
	{
		UInputMappingContext* Ctx = NewObject<UInputMappingContext>(this, TEXT("IMC_CocheDefecto"));

		// En pantalla dividida las flechas son del jugador 2: el J1 solo usa WASD
		const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
		const bool bFlechas = !(GI && GI->GetNumeroJugadores() > 1);

		Ctx->MapKey(AccionAcelerar, EKeys::W);
		if (bFlechas) { Ctx->MapKey(AccionAcelerar, EKeys::Up); }
		// mandos genericos: zona muerta pequena en gatillos (no aceleran ni frenan solos si no vuelven a 0)
		auto ZonaMuerta = [Ctx](float Baja, float Alta)
		{
			UInputModifierDeadZone* Z = NewObject<UInputModifierDeadZone>(Ctx);
			Z->LowerThreshold = Baja;
			Z->UpperThreshold = Alta;
			Z->Type = EDeadZoneType::Axial;
			return Z;
		};
		Ctx->MapKey(AccionAcelerar, EKeys::Gamepad_RightTriggerAxis).Modifiers.Add(ZonaMuerta(0.05f, 0.97f));

		Ctx->MapKey(AccionFrenar, EKeys::S);
		if (bFlechas) { Ctx->MapKey(AccionFrenar, EKeys::Down); }
		Ctx->MapKey(AccionFrenar, EKeys::Gamepad_LeftTriggerAxis).Modifiers.Add(ZonaMuerta(0.05f, 0.97f));

		Ctx->MapKey(AccionDireccion, EKeys::D);
		if (bFlechas) { Ctx->MapKey(AccionDireccion, EKeys::Right); }
		{
			// stick: zona muerta contra la deriva y curva suave (en recta a 300 km/h un toque no te tira al muro)
			FEnhancedActionKeyMapping& Stick = Ctx->MapKey(AccionDireccion, EKeys::Gamepad_LeftX);
			Stick.Modifiers.Add(ZonaMuerta(0.12f, 0.98f));
			UInputModifierResponseCurveExponential* Curva = NewObject<UInputModifierResponseCurveExponential>(Ctx);
			// sensibilidad (ajustes de controles): mas sensible = curva menos pronunciada
			const float Sens = AjustesJuego::Get(AjustesJuego::EOpcion::Sensibilidad) / 10.f;
			Curva->CurveExponent = FVector(FMath::Clamp(1.3f / Sens, 0.8f, 2.4f), 1.f, 1.f);
			Stick.Modifiers.Add(Curva);
		}
		Ctx->MapKey(AccionDireccion, EKeys::A).Modifiers.Add(NewObject<UInputModifierNegate>(Ctx));
		if (bFlechas) { Ctx->MapKey(AccionDireccion, EKeys::Left).Modifiers.Add(NewObject<UInputModifierNegate>(Ctx)); }

		Ctx->MapKey(AccionFrenoMano, EKeys::SpaceBar);
		Ctx->MapKey(AccionFrenoMano, EKeys::Gamepad_FaceButton_Bottom);

		Ctx->MapKey(AccionReiniciar, EKeys::R);
		Ctx->MapKey(AccionReiniciar, EKeys::Gamepad_FaceButton_Top);

		Ctx->MapKey(AccionCamara, EKeys::C);
		Ctx->MapKey(AccionCamara, EKeys::Gamepad_FaceButton_Right);

		Ctx->MapKey(AccionDRS, EKeys::E);
		Ctx->MapKey(AccionDRS, EKeys::Gamepad_FaceButton_Left);

		// Cambio manual: levas como en un volante de F1
		Ctx->MapKey(AccionSubirMarcha, EKeys::LeftShift);
		Ctx->MapKey(AccionSubirMarcha, EKeys::RightShift);
		Ctx->MapKey(AccionSubirMarcha, EKeys::MouseScrollUp);
		Ctx->MapKey(AccionBajarMarcha, EKeys::RightControl);
		Ctx->MapKey(AccionBajarMarcha, EKeys::MouseScrollDown);
		Ctx->MapKey(AccionSubirMarcha, EKeys::Gamepad_RightShoulder);
		Ctx->MapKey(AccionBajarMarcha, EKeys::LeftControl);
		Ctx->MapKey(AccionBajarMarcha, EKeys::Gamepad_LeftShoulder);
		Ctx->MapKey(AccionCambioManual, EKeys::M);
		Ctx->MapKey(AccionCambioManual, EKeys::Gamepad_Special_Left);
		Ctx->MapKey(AccionRetrovisor, EKeys::V);
		Ctx->MapKey(AccionCamaraAtras, EKeys::X);
		Ctx->MapKey(AccionCamaraAtras, EKeys::Gamepad_DPad_Down);
		Ctx->MapKey(AccionMirarAtras, EKeys::B);
		Ctx->MapKey(AccionMirarAtras, EKeys::Gamepad_LeftThumbstick);
		Ctx->MapKey(AccionRetrovisor, EKeys::Gamepad_RightThumbstick);

		Ctx->MapKey(AccionNeumaticoBlando, EKeys::One);
		Ctx->MapKey(AccionNeumaticoBlando, EKeys::Gamepad_DPad_Left);
		Ctx->MapKey(AccionNeumaticoMedio, EKeys::Two);
		Ctx->MapKey(AccionNeumaticoMedio, EKeys::Gamepad_DPad_Up);
		Ctx->MapKey(AccionNeumaticoDuro, EKeys::Three);
		Ctx->MapKey(AccionNeumaticoDuro, EKeys::Gamepad_DPad_Right);
		// gomas de lluvia en el stick derecho (libre): empujarlo a la izquierda / derecha
		Ctx->MapKey(AccionNeumaticoIntermedio, EKeys::Four);
		Ctx->MapKey(AccionNeumaticoIntermedio, EKeys::Gamepad_RightStick_Left);
		Ctx->MapKey(AccionNeumaticoLluvia, EKeys::Five);
		Ctx->MapKey(AccionNeumaticoLluvia, EKeys::Gamepad_RightStick_Right);

		ContextoEntrada = Ctx;
	}
}

void ACarreraVehiculo::PawnClientRestart()
{
	CrearEntradaPorDefecto();

	Super::PawnClientRestart();

	// Coche de un jugador: cambio manual por defecto (-CambioAuto para automatico) y retrovisor
	if (!bEsBot)
	{
		const UCarreraGameInstance* GIc = GetGameInstance<UCarreraGameInstance>();
		const bool bManualMenu = !(GIc && GIc->bVieneDelMenu) || GIc->bCambioManual;
		SetCambioManual(bManualMenu && !FParse::Param(FCommandLine::Get(), TEXT("CambioAuto")));
		PrepararRetrovisor();
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Sub->RemoveMappingContext(ContextoEntrada);
			Sub->AddMappingContext(ContextoEntrada, 0);
		}
	}
}

void ACarreraVehiculo::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);
	CrearEntradaPorDefecto();

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC)
	{
		return;
	}

	EIC->BindAction(AccionAcelerar, ETriggerEvent::Triggered, this, &ACarreraVehiculo::Acelerar);
	EIC->BindAction(AccionAcelerar, ETriggerEvent::Completed, this, &ACarreraVehiculo::Acelerar);

	EIC->BindAction(AccionFrenar, ETriggerEvent::Triggered, this, &ACarreraVehiculo::Frenar);
	EIC->BindAction(AccionFrenar, ETriggerEvent::Completed, this, &ACarreraVehiculo::Frenar);

	EIC->BindAction(AccionDireccion, ETriggerEvent::Triggered, this, &ACarreraVehiculo::Direccion);
	EIC->BindAction(AccionDireccion, ETriggerEvent::Completed, this, &ACarreraVehiculo::Direccion);

	EIC->BindAction(AccionFrenoMano, ETriggerEvent::Started, this, &ACarreraVehiculo::FrenoManoPulsado);
	EIC->BindAction(AccionFrenoMano, ETriggerEvent::Completed, this, &ACarreraVehiculo::FrenoManoSoltado);

	EIC->BindAction(AccionReiniciar, ETriggerEvent::Started, this, &ACarreraVehiculo::Reiniciar);
	EIC->BindAction(AccionCamara, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarCamara);
	EIC->BindAction(AccionDRS, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarDRS);
	EIC->BindAction(AccionNeumaticoBlando, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarBlando);
	EIC->BindAction(AccionNeumaticoMedio, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarMedio);
	EIC->BindAction(AccionNeumaticoDuro, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarDuro);
	EIC->BindAction(AccionNeumaticoIntermedio, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarIntermedio);
	EIC->BindAction(AccionNeumaticoLluvia, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarLluvia);
	EIC->BindAction(AccionSubirMarcha, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarSubir);
	EIC->BindAction(AccionBajarMarcha, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarBajar);
	EIC->BindAction(AccionCambioManual, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarCambioManual);
	EIC->BindAction(AccionRetrovisor, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarRetrovisor);
	EIC->BindAction(AccionCamaraAtras, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarCamaraAtras);
	EIC->BindAction(AccionMirarAtras, ETriggerEvent::Started, this, &ACarreraVehiculo::PulsarMirarAtras);
	EIC->BindAction(AccionMirarAtras, ETriggerEvent::Completed, this, &ACarreraVehiculo::SoltarMirarAtras);
}

void ACarreraVehiculo::Acelerar(const FInputActionValue& Valor)
{
	EntradaGas = Valor.Get<float>();
	AplicarPedales();
}

void ACarreraVehiculo::Frenar(const FInputActionValue& Valor)
{
	EntradaFreno = Valor.Get<float>();
	AplicarPedales();
}

void ACarreraVehiculo::ConducirAutomatico(float Gas, float Freno, float Dir)
{
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	if (Mov->GetTargetGear() < 0 || Mov->GetCurrentGear() < 0)
	{
		Mov->SetTargetGear(1, true);
	}
	Mov->SetThrottleInput(Gas);
	Mov->SetBrakeInput(Freno);
	Mov->SetSteeringInput(Dir);
	Mov->SetHandbrakeInput(false);
}

void ACarreraVehiculo::AplicarPedales()
{
	if (bVueltaHonor)
	{
		return;   // lo conduce el GameMode
	}
	// los bots siguen rodando despues de la meta (vuelta de honor); los jugadores pasan a bVueltaHonor
	const bool bBloqueado = (bCarreraTerminada && !bEsBot) || !bPuedeConducir;
	float Gas = (bBloqueado || bCorteInyeccion) ? 0.f : EntradaGas;
	// ayuda a la frenada (accesibilidad): frena por el jugador y levanta el gas antes de las curvas
	const float Freno = FMath::Max(EntradaFreno, AyudaFreno);
	Gas *= 1.f - FMath::Clamp(AyudaFreno * 2.f, 0.f, 1.f);
	if (LimiteVelocidadKmh > 0.f && GetVelocidadKmh() > LimiteVelocidadKmh)
	{
		Gas = 0.f;
	}
	Gas *= FactorTraccion;
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	if (Mov->GetCurrentGear() < 0 || Mov->GetTargetGear() < 0)
	{
		// en marcha atras manual: S acelera hacia atras y W frena
		Mov->SetThrottleInput(bBloqueado ? 0.f : EntradaFreno);
		Mov->SetBrakeInput(EntradaGas);
	}
	else
	{
		Mov->SetThrottleInput(Gas);
		Mov->SetBrakeInput(Freno);
	}
}

void ACarreraVehiculo::ActualizarAyudaFrenada()
{
	const float Antes = AyudaFreno;
	AyudaFreno = 0.f;
	ACarreraGameMode* GM = GetWorld()->GetAuthGameMode<ACarreraGameMode>();
	if (!AjustesJuego::Get(AjustesJuego::EOpcion::AyudaFrenada) || !GM || !bPuedeConducir || bCarreraTerminada || LimiteVelocidadKmh > 0.f)
	{
		if (Antes > 0.f) { AplicarPedales(); }
		return;
	}
	const TArray<FVector>& T = GM->GetTrazado();
	const TArray<float>& VelT = GM->GetVelocidadesTrazado();
	const TArray<float>& Dist = GM->GetDistanciasTrazado();
	const int32 N = T.Num();
	if (N < 10 || VelT.Num() != N || Dist.Num() != N)
	{
		return;
	}
	IndiceAyuda = GM->PuntoTrazadoCercano(GetActorLocation(), IndiceAyuda);
	const float V = GetVelocity().Size2D();
	// velocidad maxima con la que aun se frena a tiempo para cada punto de delante (deceleracion ~2,6 g)
	constexpr float Frenada = 2600.f;
	const float Alcance = V * V / (2.f * Frenada) + 3000.f;
	float Objetivo = TNumericLimits<float>::Max();
	const float Largo = GM->GetLongitudVuelta();
	for (int32 k = 1; k < N; ++k)
	{
		const int32 i = (IndiceAyuda + k) % N;
		float D = Dist[i] - Dist[IndiceAyuda];
		if (D < 0.f) { D += Largo; }
		if (D > Alcance) { break; }
		const float Vi = VelT[i] * 0.97f;
		Objetivo = FMath::Min(Objetivo, FMath::Sqrt(Vi * Vi + 2.f * Frenada * D));
	}
	if (V > Objetivo)
	{
		AyudaFreno = FMath::Clamp((V - Objetivo) / 600.f + 0.25f, 0.f, 1.f);
	}
	if (AyudaFreno > 0.f || Antes > 0.f)
	{
		AplicarPedales();
	}
}

// ---------------------------------------------------------------- Caja de cambios

void ACarreraVehiculo::SetCambioManual(bool bManual)
{
	bCambioManual = bManual && !bEsBot;
	bCorteInyeccion = false;
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	Mov->SetUseAutomaticGears(!bCambioManual);
	// tambien en la configuracion: si Chaos recrea el vehiculo (al cambiar ruedas o fisica) vuelve a leerla
	if (UChaosWheeledVehicleMovementComponent* MovR = Cast<UChaosWheeledVehicleMovementComponent>(Mov))
	{
		MovR->TransmissionSetup.bUseAutomaticGears = !bCambioManual;
	}
	if (bCambioManual && Mov->GetCurrentGear() == 0)
	{
		Mov->SetTargetGear(1, true);
	}
}

void ACarreraVehiculo::SubirMarcha()
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	if (!bCambioManual || !Mov)
	{
		return;
	}
	const int32 Marcha = FMath::Max(Mov->GetTargetGear(), Mov->GetCurrentGear());
	if (Marcha < 1)
	{
		Mov->SetTargetGear(1, true);
	}
	else if (Marcha < Mov->TransmissionSetup.ForwardGearRatios.Num())
	{
		Mov->SetTargetGear(Marcha + 1, true);  // cambio sin embrague, como las levas de un F1
	}
	UE_LOG(LogTemp, Verbose, TEXT("Marcha arriba: %d -> %d"), Marcha, Mov->GetTargetGear());
	AplicarPedales();
}

void ACarreraVehiculo::BajarMarcha()
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	if (!bCambioManual || !Mov)
	{
		return;
	}
	const int32 Marcha = Mov->GetTargetGear();
	const TArray<float>& Rel = Mov->TransmissionSetup.ForwardGearRatios;
	if (Marcha <= 1 || Marcha > Rel.Num())
	{
		return;
	}
	// como en un F1 real, la centralita no deja bajar si el motor se pasaria de vueltas
	const float RPMTrasBajar = Mov->GetEngineRotationSpeed() * Rel[Marcha - 2] / FMath::Max(0.01f, Rel[Marcha - 1]);
	if (RPMTrasBajar > Mov->EngineSetup.MaxRPM * 1.03f)
	{
		return;
	}
	Mov->SetTargetGear(Marcha - 1, true);
}

float ACarreraVehiculo::GetFraccionRPM() const
{
	const UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovementComponent());
	return (Mov && Mov->EngineSetup.MaxRPM > 0.f) ? FMath::Clamp(Mov->GetEngineRotationSpeed() / Mov->EngineSetup.MaxRPM, 0.f, 1.f) : 0.f;
}

void ACarreraVehiculo::ActualizarCambioManual()
{
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	// Chaos vuelve a automatico cada vez que recrea el vehiculo: entonces ignora las marchas que metemos
	if (Mov->GetUseAutoGears())
	{
		Mov->SetUseAutomaticGears(false);
	}
	const int32 Marcha = Mov->GetCurrentGear();
	const float Velocidad = Mov->GetForwardSpeed(); // cm/s
	int32 Nueva = Marcha;
	if (Marcha == 0 && EntradaGas > 0.1f)
	{
		Nueva = 1;
	}
	else if (Marcha > 1 && FMath::Abs(Velocidad) < 280.f)
	{
		Nueva = 1;   // parado en una marcha larga: vuelve a primera para poder arrancar
	}
	else if (Marcha >= 0 && Marcha <= 1 && EntradaFreno > 0.3f && EntradaGas < 0.1f && FMath::Abs(Velocidad) < 120.f)
	{
		Nueva = -1;  // parado y frenando: marcha atras
	}
	else if (Marcha < 0 && EntradaGas > 0.1f && Velocidad > -120.f)
	{
		Nueva = 1;
	}
	if (Nueva != Marcha)
	{
		Mov->SetTargetGear(Nueva, true);
	}
	// limitador de revoluciones: sin el, Chaos sigue empujando aunque el motor este al maximo
	const float Fraccion = GetFraccionRPM();
	bCorteInyeccion = Marcha > 0 && (bCorteInyeccion ? Fraccion > 0.97f : Fraccion >= 0.995f);
	AplicarPedales();
}

void ACarreraVehiculo::ActualizarMarchaAtras()
{
	// cambio automatico: la reversa solo entra parado y frenando; se sale al acelerar
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	if (!Mov)
	{
		return;
	}
	const int32 Marcha = Mov->GetTargetGear();
	const float Velocidad = Mov->GetForwardSpeed(); // cm/s
	if (Marcha >= 0 && EntradaFreno > 0.3f && EntradaGas < 0.1f && FMath::Abs(Velocidad) < 120.f && bPuedeConducir)
	{
		Mov->SetTargetGear(-1, true);
		AplicarPedales();
	}
	else if (Marcha < 0 && (EntradaGas > 0.1f || EntradaFreno < 0.05f) && Velocidad > -120.f)
	{
		Mov->SetTargetGear(EntradaGas > 0.1f ? 1 : 0, true);
		AplicarPedales();
	}
	else if (Marcha < 0)
	{
		AplicarPedales();
	}
}

// ---------------------------------------------------------------- Retrovisor

void ACarreraVehiculo::PrepararRetrovisor()
{
	if (bEsBot || TexturaRetrovisor)
	{
		return;
	}
	TexturaRetrovisor = UKismetRenderingLibrary::CreateRenderTarget2D(this, 640, 200, RTF_RGBA8);
	// encima de la cabeza del piloto, mirando hacia atras (el propio coche no se pinta)
	FVector Pos = PosicionCabina + FVector(-10.f, 0.f, 45.f);
	if (PosicionCabina.IsZero())
	{
		const FBox Caja = GetMesh()->GetSkinnedAsset() ? GetMesh()->GetSkinnedAsset()->GetBounds().GetBox() : FBox(FVector(-200.f), FVector(200.f));
		Pos = FVector(0.f, 0.f, Caja.Max.Z + 30.f);
	}
	Retrovisor->SetRelativeLocationAndRotation(Pos, FRotator(-4.f, 180.f, 0.f));
	Retrovisor->TextureTarget = TexturaRetrovisor;
	Retrovisor->HiddenActors.AddUnique(this);
	Retrovisor->bCaptureEveryFrame = bRetrovisorVisible;
}

void ACarreraVehiculo::AlternarRetrovisor()
{
	bRetrovisorVisible = !bRetrovisorVisible;
	Retrovisor->bCaptureEveryFrame = bRetrovisorVisible && TexturaRetrovisor;
}

// ---------------------------------------------------------------- Camara dinamica

void ACarreraVehiculo::ActualizarCamara(float DeltaSeconds)
{
	if (!bCamaraInicialAplicada)
	{
		// Pruebas: -CamaraInicial=2 empieza en la camara de cabina
		bCamaraInicialAplicada = true;
		CampoVisionBase = Camara->FieldOfView;
		int32 Inicial = 0;
		if (const UCarreraGameInstance* GIc = GetGameInstance<UCarreraGameInstance>())
		{
			Inicial = GIc->bVieneDelMenu ? GIc->CamaraInicial : 0;
		}
		FParse::Value(FCommandLine::Get(), TEXT("CamaraInicial="), Inicial);
		if (Inicial != 0)
		{
			SetModoCamara(Inicial);
		}
	}
	if (DeltaSeconds <= 0.f)
	{
		return;
	}
	const float Kmh = GetVelocidadKmh();

	// persecucion: algo mas de campo de vision a mas velocidad y la camara mira hacia dentro de la curva
	// accesibilidad: sin movimiento de camara el campo de vision no se abre con la velocidad
	const float Mov = AjustesJuego::Get(AjustesJuego::EOpcion::MovimientoCamara) ? 1.f : 0.f;
	const float Fov = CampoVisionBase + (ExtraCampoVision + CampoVisionExtra * FMath::Clamp(Kmh / 300.f, 0.f, 1.f)) * Mov;
	Camara->SetFieldOfView(FMath::FInterpTo(Camara->FieldOfView, Fov, DeltaSeconds, 2.f));
	const float Guinada = FMath::RadiansToDegrees(GetMesh()->GetPhysicsAngularVelocityInRadians().Z);
	GuinadaSuave = FMath::FInterpTo(GuinadaSuave, Guinada, DeltaSeconds, 4.f);
	const float Objetivo = FMath::Clamp(GuinadaSuave * 0.12f, -GiroCamaraEnCurva, GiroCamaraEnCurva) * FMath::Clamp(Kmh / 60.f, 0.f, 1.f);
	FRotator Rot = BrazoCamara->GetRelativeRotation();
	// mirar atras: la camara de persecucion se da la vuelta (sin suavizado, como en los juegos de carreras)
	Rot.Yaw = bMirandoAtras ? 180.f : (FMath::Abs(Rot.Yaw) > 90.f ? Objetivo : FMath::FInterpTo(Rot.Yaw, Objetivo, DeltaSeconds, 3.f));
	BrazoCamara->SetRelativeRotation(Rot);
	CamaraInterior->SetRelativeRotation(FRotator(bMirandoAtras ? 0.f : PitchInterior, bMirandoAtras ? 180.f : 0.f, 0.f));

	// cabina: la cabeza del piloto se mueve un poco con las fuerzas g (frenada, curva)
	const FVector Vel = GetVelocity();
	const FVector Acel = (Vel - VelocidadAnterior) / DeltaSeconds;
	VelocidadAnterior = Vel;
	const FVector G = GetActorTransform().InverseTransformVectorNoScale(Acel) / 981.f;
	const FVector Desplazamiento(FMath::Clamp(-G.X * CabezaPorG, -5.f, 5.f), FMath::Clamp(-G.Y * CabezaPorG, -5.f, 5.f), 0.f);
	CabezaSuavizada = FMath::VInterpTo(CabezaSuavizada, Desplazamiento, DeltaSeconds, 5.f);
	if (ModoCamara == 3)
	{
		CamaraInterior->SetRelativeLocation(PosicionInteriorBase + CabezaSuavizada);
	}
}

void ACarreraVehiculo::Direccion(const FInputActionValue& Valor)
{
	if (bVueltaHonor)
	{
		return;
	}
	GetVehicleMovementComponent()->SetSteeringInput(Valor.Get<float>());
}

void ACarreraVehiculo::FrenoManoPulsado(const FInputActionValue& Valor)
{
	GetVehicleMovementComponent()->SetHandbrakeInput(true);
}

void ACarreraVehiculo::FrenoManoSoltado(const FInputActionValue& Valor)
{
	GetVehicleMovementComponent()->SetHandbrakeInput(!bPuedeConducir);
}

void ACarreraVehiculo::Reiniciar(const FInputActionValue& Valor)
{
	VolverAlCheckpoint();
}

// ---------------------------------------------------------------- Camaras

void ACarreraVehiculo::ColocarCamaraInterior()
{
	const FBox Caja = GetMesh()->GetSkinnedAsset() ? GetMesh()->GetSkinnedAsset()->GetBounds().GetBox() : FBox(FVector(-200.f), FVector(200.f));
	const float Largo = Caja.Max.X - Caja.Min.X;
	const float Alto = Caja.Max.Z - Caja.Min.Z;
	FVector Pos = FVector::ZeroVector;
	float Fov = CampoVisionInterior;
	switch (ModoCamara)
	{
	case 4: // T-cam: sobre la toma de aire, como en la tele
		Pos = PosicionTCam;
		PitchInterior = -4.f;
		break;
	case 5: // morro: pegada al asfalto, encima del morro y detras del aleron delantero
		Pos = FVector(Caja.Max.X - Largo * 0.2f, 0.f, Caja.Min.Z + Alto * 0.42f);
		PitchInterior = -1.f;
		Fov = 96.f;
		break;
	case 7: // onboard: detras y encima del casco, como la camara de la tele sobre el piloto
		Pos = PosicionCabina + FVector(-52.f, 0.f, 78.f);
		PitchInterior = -11.f;
		Fov = 84.f;
		break;
	case 6: // ponton: en el lateral izquierdo, mirando hacia delante junto a la rueda delantera
		Pos = FVector(Caja.Min.X + Largo * 0.46f, -FMath::Max(40.f, Caja.Max.Y * 0.62f), Caja.Min.Z + Alto * 0.5f);
		PitchInterior = -2.f;
		Fov = 92.f;
		break;
	default: // 3 cabina: casco del piloto, por encima del halo (como la vista de a bordo de las retransmisiones)
		Pos = PosicionCabina.IsZero() ? FVector(Caja.Max.X * 0.15f, 0.f, Caja.Max.Z + 25.f) : PosicionCabina + FVector(-14.f, 0.f, 15.f);
		PitchInterior = -5.f;
		Fov = 92.f;
		break;
	}
	PosicionInteriorBase = Pos;
	CamaraInterior->SetRelativeLocationAndRotation(Pos, FRotator(PitchInterior, 0.f, 0.f));
	CamaraInterior->FieldOfView = Fov;
}

void ACarreraVehiculo::SetModoCamara(int32 Modo)
{
	ModoCamara = ((Modo % NumModosCamara) + NumModosCamara) % NumModosCamara;
	for (int32 k = 0; k < NumModosCamara && !TieneModo(ModoCamara); ++k)
	{
		ModoCamara = (ModoCamara + 1) % NumModosCamara;
	}
	const bool bInterior = ModoCamara >= 3;
	if (bInterior)
	{
		ColocarCamaraInterior();
	}
	else
	{
		const float Brazos[3] = { BrazoCerca, BrazoLejos, BrazoAlto };
		const float Alturas[3] = { AlturaCerca, AlturaLejos, AlturaAlta };
		BrazoCamara->TargetArmLength = Brazos[ModoCamara];
		BrazoCamara->SocketOffset = FVector(0.f, 0.f, Alturas[ModoCamara]);
		FRotator Rot = BrazoCamara->GetRelativeRotation();
		Rot.Pitch = ModoCamara == 2 ? -17.f : PitchBrazo;
		BrazoCamara->SetRelativeRotation(Rot);
	}
	// La vista usa la primera camara activa del coche
	Camara->SetActive(!bInterior);
	CamaraInterior->SetActive(bInterior);
	if (CascoPiloto)
	{
		CascoPiloto->SetVisibility(ModoCamara != 3);
	}
	if (ViseraPiloto)
	{
		ViseraPiloto->SetVisibility(ModoCamara != 3);
	}
}

void ACarreraVehiculo::CambiarCamara()
{
	int32 Siguiente = (ModoCamara + 1) % NumModosCamara;
	for (int32 k = 0; k < NumModosCamara && !TieneModo(Siguiente); ++k)
	{
		Siguiente = (Siguiente + 1) % NumModosCamara;
	}
	SetModoCamara(Siguiente);
}

void ACarreraVehiculo::CambiarCamaraAtras()
{
	int32 Anterior = (ModoCamara + NumModosCamara - 1) % NumModosCamara;
	for (int32 k = 0; k < NumModosCamara && !TieneModo(Anterior); ++k)
	{
		Anterior = (Anterior + NumModosCamara - 1) % NumModosCamara;
	}
	SetModoCamara(Anterior);
}

FText ACarreraVehiculo::NombreModoCamara(int32 Modo)
{
	switch (Modo)
	{
	case 1:  return FText::FromString(TEXT("PERSECUCIÓN LEJANA"));
	case 2:  return FText::FromString(TEXT("HELICÓPTERO"));
	case 3:  return FText::FromString(TEXT("CABINA"));
	case 4:  return FText::FromString(TEXT("T-CAM"));
	case 5:  return FText::FromString(TEXT("MORRO"));
	case 6:  return FText::FromString(TEXT("PONTÓN"));
	case 7:  return FText::FromString(TEXT("ONBOARD"));
	default: return FText::FromString(TEXT("PERSECUCIÓN CERCANA"));
	}
}

FText ACarreraVehiculo::GetNombreCamara() const
{
	if (ModoCamara == 3 && PosicionCabina.IsZero())
	{
		return FText::FromString(TEXT("CÁMARA TECHO"));
	}
	// numeracion solo entre las vistas que existen
	int32 Numero = 0;
	for (int32 k = 0; k <= ModoCamara; ++k) { Numero += ModoActivo(k) ? 1 : 0; }
	return FText::Format(FText::FromString(TEXT("CÁMARA {0}  ({1}/{2})")), NombreModoCamara(ModoCamara),
		FText::AsNumber(Numero), FText::AsNumber(NumModosActivos()));
}

void ACarreraVehiculo::ConfigurarComoBot()
{
	bEsBot = true;
	FaroIzquierdo->SetCastShadows(false);
	FaroDerecho->SetCastShadows(false);
	Camara->SetActive(false);
	CamaraInterior->SetActive(false);
}

// ---------------------------------------------------------------- Utilidades

void ACarreraVehiculo::VolverAlCheckpoint()
{
	// salida de pista o coche atascado: bandera amarilla donde estaba (y a veces safety car)
	if (ACarreraGameMode* GM = GetWorld() ? GetWorld()->GetAuthGameMode<ACarreraGameMode>() : nullptr)
	{
		GM->RegistrarIncidente(this);
	}
	FVector Pos = bTieneCheckpoint ? UltimoCheckpoint.GetLocation() : GetActorLocation();
	const float Yaw = bTieneCheckpoint ? UltimoCheckpoint.Rotator().Yaw : GetActorRotation().Yaw;
	Pos.Z += 50.f;

	SetActorLocationAndRotation(Pos, FRotator(0.f, Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetMesh()->SetPhysicsLinearVelocity(FVector::ZeroVector);
	GetMesh()->SetPhysicsAngularVelocityInDegrees(FVector::ZeroVector);
}

float ACarreraVehiculo::GetVelocidadKmh() const
{
	if (bEnRepeticion)
	{
		return KmhRepeticion;
	}
	// GetForwardSpeed devuelve cm/s
	return FMath::Abs(GetVehicleMovementComponent()->GetForwardSpeed()) * 0.036f;
}

int32 ACarreraVehiculo::GetMarcha() const
{
	return GetVehicleMovementComponent()->GetCurrentGear();
}

float ACarreraVehiculo::GetTiempoVueltaActual() const
{
	if (VueltaActual <= 0 || bCarreraTerminada || !GetWorld())
	{
		return 0.f;
	}
	return GetWorld()->GetTimeSeconds() - TiempoInicioVuelta;
}
