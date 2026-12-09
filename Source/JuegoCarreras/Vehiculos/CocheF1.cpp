#include "Vehiculos/CocheF1.h"
#include "Core/AjustesJuego.h"
#include "Core/Medidor.h"
#include "Components/SphereComponent.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "Camera/CameraComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkinnedAsset.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Particles/ParticleSystem.h"
#include "Particles/ParticleSystemComponent.h"
#include "UObject/ConstructorHelpers.h"
#include "Carrera/CarreraGameMode.h"
#include "Core/CarreraGameInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "Kismet/GameplayStatics.h"
#include "UI/Escuderias.h"

// ---------------------------------------------------------------- Ruedas

static void ConfigurarRuedaF1(UChaosVehicleWheel* R)
{
	R->WheelRadius = 35.4f;
	R->FrictionForceMultiplier = 4.2f;
	R->CorneringStiffness = 1700.f;
	R->SideSlipModifier = 1.f;
	R->SlipThreshold = 20.f;
	R->SkidThreshold = 20.f;
	// suspension de F1: dura y con poco recorrido. Con 5 cm y poca amortiguacion las ruedas temblaban
	// sobre los triangulos del asfalto importado: algo mas de recorrido, mas amortiguacion y suavizado.
	R->SuspensionMaxRaise = 7.f;
	R->SuspensionMaxDrop = 7.f;
	R->SpringRate = 420.f;
	R->SpringPreload = 120.f;
	R->SuspensionDampingRatio = 0.95f;
	R->SuspensionSmoothing = 7;
	R->WheelLoadRatio = 0.5f;
	R->SweepShape = ESweepShape::Shapecast;
	R->bABSEnabled = true;
}

UCarreraRuedaF1Delantera::UCarreraRuedaF1Delantera()
{
	ConfigurarRuedaF1(this);
	WheelWidth = 30.f;
	MaxSteerAngle = 22.f;
	MaxBrakeTorque = 3800.f;
	CorneringStiffness = 1600.f;
}

UCarreraRuedaF1Trasera::UCarreraRuedaF1Trasera()
{
	ConfigurarRuedaF1(this);
	WheelWidth = 40.f;
	MaxBrakeTorque = 2800.f;
	CorneringStiffness = 2500.f; // la trasera agarra mas de lado: la cola no se escapa al girar
	MaxHandBrakeTorque = 3500.f;
	bTractionControlEnabled = true;
}

// ---------------------------------------------------------------- Coche

void ACocheF1::ConfigurarF1(const TCHAR* Malla, float RadioRuedaCm, const FVector& Cabina, const FVector& TCam)
{
	FConfigVariedad C;
	C.Malla = Malla;
	C.Anim = TEXT("/Game/F1/ABP_F1_Chaos");
	// Configurar() necesita clases de rueda por ruta; luego se cambian por las de F1
	C.RuedaDelantera = TEXT("/Game/VehicleVarietyVol2/Blueprints/Sedan/Sedan_Config/BP_Sedan_FrontWheel_Chaos");
	C.RuedaTrasera = TEXT("/Game/VehicleVarietyVol2/Blueprints/Sedan/Sedan_Config/BP_Sedan_RearWheel_Chaos");
	C.Masa = 798.f;
	C.Par = 470.f;   // antes 620: salia disparado; ahora 0-100 en ~2,8 s y 0-200 en ~6 s
	C.RPM = 13000.f;
	C.Traccion = EVehicleDifferential::RearWheelDrive;
	C.CentroMasa = FVector(5.f, 0.f, 8.f); // bajo: con 4 g de agarre lateral un centro de masa alto hace volcar
	C.bCentroMasa = true;
	C.DistanciaCamara = 560.f;
	C.AlturaCamara = -45.f;
	C.Faro = FVector(270.f, 35.f, 30.f);
	C.FrenoMaximo = 3800.f;
	C.RadioRueda = RadioRuedaCm;
	Configurar(C);
	// DRS: si el coche tiene la aleta del aleron trasero separada (Scripts/importar_aleta_f1.py), se carga
	{
		FString Paquete, Objeto;
		if (FString(Malla).Split(TEXT("."), &Paquete, &Objeto))
		{
			MallaAleta = LoadObject<UStaticMesh>(nullptr, *(Paquete + TEXT("_Aleta.") + Objeto + TEXT("_Aleta")), nullptr, LOAD_NoWarn | LOAD_Quiet);
		}
	}

	UChaosWheeledVehicleMovementComponent* Mov = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	for (int32 i = 0; i < Mov->WheelSetups.Num(); ++i)
	{
		Mov->WheelSetups[i].WheelClass = i < 2 ? UCarreraRuedaF1Delantera::StaticClass() : UCarreraRuedaF1Trasera::StaticClass();
	}

	// El hueso Root del FBX de Blender lleva escala x100. Chaos coloca cada rueda relativa al hueso del
	// cuerpo de fisica (LocateBoneOffset) y con esa escala divide su posicion entre 100: las cuatro ruedas
	// quedaban amontonadas en el centro y el coche se apoyaba en la cola. Se compensa con AdditionalOffset.
	if (const USkinnedAsset* Asset = GetMesh()->GetSkinnedAsset())
	{
		const FMatrix Raiz = Asset->GetComposedRefPoseMatrix(TEXT("Root"));
		FMatrix RaizSinEscala = Raiz;
		RaizSinEscala.RemoveScaling();
		for (FChaosWheelSetup& Rueda : Mov->WheelSetups)
		{
			const FVector PosHueso = Asset->GetComposedRefPoseMatrix(Rueda.BoneName).GetOrigin();
			Rueda.AdditionalOffset = RaizSinEscala.InverseTransformPosition(PosHueso) - Raiz.InverseTransformPosition(PosHueso);
		}
	}

	// Aerodinamica: la carga crece con el cuadrado de la velocidad (a 250 km/h ~ 1,5 veces su peso)
	Mov->ChassisWidth = 190.f;
	Mov->ChassisHeight = 100.f;
	Mov->DragCoefficient = DragNormal;
	Mov->DownforceCoefficient = CargaNormal;

	// Motor: curva de par plana y alta (los valores se normalizan con MaxTorque)
	FRichCurve* Par = Mov->EngineSetup.TorqueCurve.GetRichCurve();
	Par->Reset();
	Par->AddKey(0.f, 0.4f);
	Par->AddKey(4000.f, 0.7f);
	Par->AddKey(10500.f, 1.f);
	Par->AddKey(13000.f, 0.9f);
	Mov->EngineSetup.EngineIdleRPM = 4000.f;
	Mov->EngineSetup.EngineBrakeEffect = 0.35f;
	Mov->EngineSetup.EngineRevUpMOI = 2.f;
	Mov->EngineSetup.EngineRevDownRate = 2500.f;

	// Caja secuencial de 8 marchas con cambios rapidisimos
	Mov->TransmissionSetup.bUseAutomaticGears = true;
	Mov->bReverseAsBrake = false;
	Mov->TransmissionSetup.bUseAutoReverse = false;
	Mov->TransmissionSetup.FinalRatio = 4.2f;
	Mov->TransmissionSetup.ForwardGearRatios = { 3.2f, 2.6f, 2.18f, 1.88f, 1.67f, 1.5f, 1.37f, 1.26f };
	Mov->TransmissionSetup.ReverseGearRatios = { 3.6f };
	Mov->TransmissionSetup.ChangeUpRPM = 12200.f;
	Mov->TransmissionSetup.ChangeDownRPM = 8000.f;
	// cambio instantaneo (sin pasar por punto muerto): cada marcha era un tiron de 1,5 g hacia delante
	Mov->TransmissionSetup.GearChangeTime = 0.f;
	Mov->TransmissionSetup.TransmissionEfficiency = 0.95f;

	// Direccion directa, que se va cerrando con la velocidad para que a 300 km/h no sea nerviosa
	Mov->SteeringSetup.SteeringType = ESteeringType::AngleRatio;
	Mov->SteeringSetup.AngleRatio = 0.8f;
	FRichCurve* Giro = Mov->SteeringSetup.SteeringCurve.GetRichCurve();
	Giro->Reset();
	Giro->AddKey(0.f, 1.f);
	Giro->AddKey(40.f, 0.65f);
	Giro->AddKey(90.f, 0.38f);
	Giro->AddKey(150.f, 0.24f);
	Giro->AddKey(200.f, 0.18f);
	Mov->SteeringInputRate.RiseRate = 2.5f;
	Mov->SteeringInputRate.FallRate = 6.f;
	// acelerador progresivo: pisarlo a fondo en curva no hace patinar la trasera de golpe
	Mov->ThrottleInputRate.RiseRate = 1.6f;
	// soltar el gas y pisar el freno tambien de forma progresiva (con teclado son todo o nada): sin cabezazos
	Mov->ThrottleInputRate.FallRate = 4.5f;
	Mov->BrakeInputRate.RiseRate = 4.f;
	Mov->BrakeInputRate.FallRate = 8.f;
	// mas inercia de giro (eje Z): el coche rota con mas aplomo y no hace trompos
	Mov->InertiaTensorScale = FVector(1.6f, 1.2f, 1.6f);

	// Valores que BeginPlay aplica a cada rueda
	AgarreRuedas = 4.2f;
	GiroMaximoRuedas = 22.f;

	// Camara baja y pegada, con algo mas de campo de vision para sentir la velocidad
	// Camara de persecucion cercana por defecto (mas "zoom"); C cambia a lejana, cabina y T-cam
	BrazoCerca = 400.f;
	AlturaCerca = 88.f;
	BrazoLejos = 640.f;
	AlturaLejos = 135.f;
	BrazoCamara->TargetArmLength = BrazoCerca;
	BrazoCamara->SocketOffset = FVector(0.f, 0.f, AlturaCerca);
	BrazoCamara->SetRelativeRotation(FRotator(-8.f, 0.f, 0.f));
	PitchBrazo = -8.f;
	// Sin retraso de posicion: con el coche a 250+ km/h la distancia que se quedaba atras dependia de lo
	// que durase cada fotograma y el coche "temblaba" en pantalla. El giro si se retrasa un poco (sensacion
	// de inercia), con pasos de calculo fijos y cortos para que no dependa de los FPS.
	BrazoCamara->bEnableCameraLag = false;
	BrazoCamara->CameraRotationLagSpeed = 9.f;
	BrazoCamara->bUseCameraLagSubstepping = true;
	BrazoCamara->CameraLagMaxTimeStep = 1.f / 240.f;
	Camara->FieldOfView = 100.f;
	IntensidadFaros = 0.f;  // un F1 no lleva faros: de noche la pista la iluminan los mastiles (ALucesPista); solo la luz roja trasera

	// Camaras de a bordo: ojos del piloto (bajo el halo) y T-cam sobre la toma de aire
	PosicionCabina = Cabina;
	PosicionTCam = TCam;
	CampoVisionInterior = 98.f;

	// Luces traseras (material emisivo creado por Scripts/luces_f1.py) y efectos de neumaticos
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatLuz(TEXT("/Game/JuegoCarreras/Materiales/M_LuzEmisiva.M_LuzEmisiva"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatBasico(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cubo(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> PHumo(TEXT("/Game/StarterContent/Particles/P_Smoke.P_Smoke"));
	static ConstructorHelpers::FObjectFinder<UParticleSystem> PChispas(TEXT("/Game/StarterContent/Particles/P_Sparks.P_Sparks"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MSpray(TEXT("/Game/JuegoCarreras/Materiales/M_SprayAgua.M_SprayAgua"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Plano(TEXT("/Engine/BasicShapes/Plane.Plane"));
	MaterialLuz = MatLuz.Succeeded() ? MatLuz.Object : (MatBasico.Succeeded() ? MatBasico.Object : nullptr);
	MallaLuz = Cubo.Succeeded() ? Cubo.Object : nullptr;
	MaterialBasico = MatBasico.Succeeded() ? MatBasico.Object : nullptr;
	// Motor: bucles hechos con grabaciones reales de F1 (Scripts/importar_sonidos.py)
	static ConstructorHelpers::FObjectFinder<USoundBase> SBajo(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_Bajo.F1_Motor_Bajo"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SMedio(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_Medio.F1_Motor_Medio"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SAlto(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_Alto.F1_Motor_Alto"));
	SonidosMotor = { SBajo.Object, SMedio.Object, SAlto.Object };
	static ConstructorHelpers::FObjectFinder<USoundBase> V10Bajo(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_V10_Bajo.F1_Motor_V10_Bajo"));
	static ConstructorHelpers::FObjectFinder<USoundBase> V10Medio(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_V10_Medio.F1_Motor_V10_Medio"));
	static ConstructorHelpers::FObjectFinder<USoundBase> V10Alto(TEXT("/Game/JuegoCarreras/Audio/F1_Motor_V10_Alto.F1_Motor_V10_Alto"));
	if (V10Bajo.Succeeded() && V10Medio.Succeeded() && V10Alto.Succeeded())
	{
		SonidosMotorV10 = { V10Bajo.Object, V10Medio.Object, V10Alto.Object };
	}
	{
		// sonidos sueltos sacados de las grabaciones (Scripts/sonidos_reales_f1.py) y sintetizados (sonidos_freno_f1.py)
		static ConstructorHelpers::FObjectFinder<USoundBase> C1(TEXT("/Game/JuegoCarreras/Audio/F1_Cambio_1.F1_Cambio_1"));
		static ConstructorHelpers::FObjectFinder<USoundBase> C2(TEXT("/Game/JuegoCarreras/Audio/F1_Cambio_2.F1_Cambio_2"));
		static ConstructorHelpers::FObjectFinder<USoundBase> C3(TEXT("/Game/JuegoCarreras/Audio/F1_Cambio_3.F1_Cambio_3"));
		static ConstructorHelpers::FObjectFinder<USoundBase> C4(TEXT("/Game/JuegoCarreras/Audio/F1_Cambio_4.F1_Cambio_4"));
		static ConstructorHelpers::FObjectFinder<USoundBase> C5(TEXT("/Game/JuegoCarreras/Audio/F1_Cambio_5.F1_Cambio_5"));
		static ConstructorHelpers::FObjectFinder<USoundBase> R1(TEXT("/Game/JuegoCarreras/Audio/F1_Reduccion_1.F1_Reduccion_1"));
		static ConstructorHelpers::FObjectFinder<USoundBase> R2(TEXT("/Game/JuegoCarreras/Audio/F1_Reduccion_2.F1_Reduccion_2"));
		static ConstructorHelpers::FObjectFinder<USoundBase> R3(TEXT("/Game/JuegoCarreras/Audio/F1_Reduccion_3.F1_Reduccion_3"));
		static ConstructorHelpers::FObjectFinder<USoundBase> R4(TEXT("/Game/JuegoCarreras/Audio/F1_Reduccion_4.F1_Reduccion_4"));
		static ConstructorHelpers::FObjectFinder<USoundBase> R5(TEXT("/Game/JuegoCarreras/Audio/F1_Reduccion_5.F1_Reduccion_5"));
		static ConstructorHelpers::FObjectFinder<USoundBase> P1(TEXT("/Game/JuegoCarreras/Audio/F1_Petardeo_1.F1_Petardeo_1"));
		static ConstructorHelpers::FObjectFinder<USoundBase> P2(TEXT("/Game/JuegoCarreras/Audio/F1_Petardeo_2.F1_Petardeo_2"));
		static ConstructorHelpers::FObjectFinder<USoundBase> P3(TEXT("/Game/JuegoCarreras/Audio/F1_Petardeo_3.F1_Petardeo_3"));
		static ConstructorHelpers::FObjectFinder<USoundBase> P4(TEXT("/Game/JuegoCarreras/Audio/F1_Petardeo_4.F1_Petardeo_4"));
		static ConstructorHelpers::FObjectFinder<USoundBase> Fr(TEXT("/Game/JuegoCarreras/Audio/F1_Freno.F1_Freno"));
		for (USoundBase* S : { C1.Object, C2.Object, C3.Object, C4.Object, C5.Object }) { if (S) { SonidosCambio.Add(S); } }
		for (USoundBase* S : { R1.Object, R2.Object, R3.Object, R4.Object, R5.Object }) { if (S) { SonidosReduccion.Add(S); } }
		for (USoundBase* S : { P1.Object, P2.Object, P3.Object, P4.Object }) { if (S) { SonidosPetardeo.Add(S); } }
		SonidoFreno = Fr.Object;
	}
	static ConstructorHelpers::FObjectFinder<USoundBase> SDerrape(TEXT("/Game/JuegoCarreras/Audio/F1_Derrape.F1_Derrape"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SPiano(TEXT("/Game/JuegoCarreras/Audio/F1_Piano.F1_Piano"));
	static ConstructorHelpers::FObjectFinder<USoundBase> SPistola(TEXT("/Game/JuegoCarreras/Audio/F1_Pistola.F1_Pistola"));
	SonidoDerrape = SDerrape.Object;
	SonidoPiano = SPiano.Object;
	SonidoPistola = SPistola.Object;
	{
		// ruedas del pack de neumaticos (zordew, CC-BY 4.0): cubierta, llanta, buje, freno y tornillos
		static ConstructorHelpers::FObjectFinder<UStaticMesh> PCub(TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_6.Object_6"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> PLla(TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_4.Object_4"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> PBuj(TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_5.Object_5"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> PFre(TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_7.Object_7"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> PTor(TEXT("/Game/JuegoCarreras/Neumaticos/Gltf/Object_8.Object_8"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> MB(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_Blando.MI_Neumatico_Blando"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> MM(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_Medio.MI_Neumatico_Medio"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> MD(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_Duro.MI_Neumatico_Duro"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> MI(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_Intermedio.MI_Neumatico_Intermedio"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> ML(TEXT("/Game/JuegoCarreras/Neumaticos/MI_Neumatico_Lluvia.MI_Neumatico_Lluvia"));
		if (PCub.Succeeded() && PLla.Succeeded())
		{
			MallasRuedaPack = { PCub.Object, PLla.Object, PBuj.Object, PFre.Object, PTor.Object };
			MatsCompuestoPack = { MB.Object, MM.Object, MD.Object, MI.Object, ML.Object };
		}
	}
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cilindro(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	MallaCilindro = Cilindro.Succeeded() ? Cilindro.Object : nullptr;

	// Casco del piloto (esfera) con visera oscura: se ve en las vistas exteriores y en la onboard
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Esfera(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	UStaticMeshComponent* Casco = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("CascoPiloto"));
	Casco->SetupAttachment(GetMesh());
	Casco->SetStaticMesh(Esfera.Succeeded() ? Esfera.Object : nullptr);
	Casco->SetRelativeLocation(Cabina + FVector(-7.f, 0.f, -3.f));
	Casco->SetRelativeScale3D(FVector(0.29f, 0.25f, 0.27f));
	Casco->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Casco->SetCastShadow(true);
	CascoPiloto = Casco;
	UStaticMeshComponent* Visera = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ViseraPiloto"));
	Visera->SetupAttachment(GetMesh());
	Visera->SetStaticMesh(MallaLuz);
	Visera->SetRelativeLocation(Cabina + FVector(5.5f, 0.f, 0.f));
	Visera->SetRelativeScale3D(FVector(0.04f, 0.17f, 0.06f));
	Visera->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	ViseraPiloto = Visera;
	SistemaHumo = PHumo.Succeeded() ? PHumo.Object : nullptr;
	SistemaChispas = PChispas.Succeeded() ? PChispas.Object : nullptr;
	MaterialSpray = MSpray.Succeeded() ? MSpray.Object : nullptr;
	MallaPlano = Plano.Succeeded() ? Plano.Object : nullptr;
}

ACocheF1Audi::ACocheF1Audi()
{
	ConfigurarF1(TEXT("/Game/F1/Audi/F1_Audi.F1_Audi"), 35.4f, FVector(6.f, 0.f, 90.f), FVector(-28.f, 0.f, 134.f));
}

ACocheF1RB22::ACocheF1RB22()
{
	ConfigurarF1(TEXT("/Game/F1/RB22/F1_RB22.F1_RB22"), 35.4f, FVector(6.f, 0.f, 90.f), FVector(-28.f, 0.f, 134.f));
}

ACocheF1Concept::ACocheF1Concept()
{
	ConfigurarF1(TEXT("/Game/F1/Concept/F1_Concept.F1_Concept"), 37.9f, FVector(40.f, 0.f, 96.f), FVector(-5.f, 0.f, 142.f));
}

ACocheF1Ferrari::ACocheF1Ferrari()
{
	ConfigurarF1(TEXT("/Game/F1/Ferrari/F1_Ferrari.F1_Ferrari"), 35.8f, FVector(16.f, 0.f, 92.f), FVector(-18.f, 0.f, 136.f));
}

ACocheF1W17::ACocheF1W17()
{
	ConfigurarF1(TEXT("/Game/F1/W17/F1_W17.F1_W17"), 35.4f, FVector(6.f, 0.f, 90.f), FVector(-28.f, 0.f, 134.f));
}

ACocheF1AMR23::ACocheF1AMR23()
{
	ConfigurarF1(TEXT("/Game/F1/AMR23/F1_AMR23.F1_AMR23"), 38.6f, FVector(18.f, 0.f, 96.f), FVector(-14.f, 0.f, 140.f));
}

ACocheF1Generico::ACocheF1Generico()
{
	ConfigurarF1(TEXT("/Game/F1/Generico/F1_Generico.F1_Generico"), 35.f, FVector(10.f, 0.f, 86.f), FVector(-26.f, 0.f, 128.f));
}

ACocheF1Cadillac::ACocheF1Cadillac()
{
	ConfigurarF1(TEXT("/Game/F1/Cadillac/F1_Cadillac.F1_Cadillac"), 35.4f, FVector(8.f, 0.f, 90.f), FVector(-26.f, 0.f, 134.f));
}

ACocheF1Alpine::ACocheF1Alpine()
{
	ConfigurarF1(TEXT("/Game/F1/Alpine/F1_Alpine.F1_Alpine"), 36.f, FVector(8.f, 0.f, 88.f), FVector(-26.f, 0.f, 132.f));
}

ACocheF1McLaren::ACocheF1McLaren()
{
	ConfigurarF1(TEXT("/Game/F1/McLaren/F1_McLaren.F1_McLaren"), 35.9f, FVector(8.f, 0.f, 90.f), FVector(-26.f, 0.f, 134.f));
}

// ---------------------------------------------------------------- DRS, neumaticos y boxes

namespace
{
	// Agarre relativo y desgaste (fraccion por km) de cada compuesto
	// Blando, Medio, Duro, Intermedio, Lluvia
	constexpr float AgarreCompuesto[5] = { 1.10f, 1.00f, 0.93f, 0.86f, 0.78f };
	constexpr float DesgastePorKm[5] = { 0.12f, 0.075f, 0.045f, 0.16f, 0.26f };
	// en mojado los lisos no evacuan agua (aquaplaning) y los de lluvia se enfrian y duran
	constexpr float AgarreMojado[5] = { 0.56f, 0.53f, 0.50f, 0.86f, 0.92f };
	constexpr float DesgasteMojado[5] = { 0.06f, 0.04f, 0.03f, 0.055f, 0.04f };
}

float ACocheF1::AgarreBase(ENeumaticoF1 N, bool bMojado)
{
	const int32 C = FMath::Clamp(static_cast<int32>(N), 0, 4);
	return bMojado ? AgarreMojado[C] : AgarreCompuesto[C];
}

float ACocheF1::DesgasteBase(ENeumaticoF1 N, bool bMojado)
{
	const int32 C = FMath::Clamp(static_cast<int32>(N), 0, 4);
	return bMojado ? DesgasteMojado[C] : DesgastePorKm[C];
}

FText ACocheF1::NombreNeumatico(ENeumaticoF1 N)
{
	switch (N)
	{
	case ENeumaticoF1::Blando: return FText::FromString(TEXT("BLANDO"));
	case ENeumaticoF1::Duro:   return FText::FromString(TEXT("DURO"));
	case ENeumaticoF1::Intermedio: return FText::FromString(TEXT("INTERMEDIO"));
	case ENeumaticoF1::Lluvia: return FText::FromString(TEXT("LLUVIA"));
	default:                   return FText::FromString(TEXT("MEDIO"));
	}
}

FLinearColor ACocheF1::ColorNeumatico(ENeumaticoF1 N)
{
	switch (N)
	{
	case ENeumaticoF1::Blando: return FLinearColor(0.95f, 0.08f, 0.08f);
	case ENeumaticoF1::Duro:   return FLinearColor(0.92f, 0.92f, 0.92f);
	case ENeumaticoF1::Intermedio: return FLinearColor(0.1f, 0.8f, 0.2f);
	case ENeumaticoF1::Lluvia: return FLinearColor(0.08f, 0.4f, 1.f);
	default:                   return FLinearColor(1.f, 0.82f, 0.05f);
	}
}

void ACocheF1::BeginPlay()
{
	Super::BeginPlay();
	// color del casco: cada coche uno distinto (estable por nombre del actor)
	if (MaterialBasico)
	{
		static const FLinearColor Colores[] = {
			FLinearColor(1.f, 0.85f, 0.05f), FLinearColor(0.9f, 0.9f, 0.95f), FLinearColor(0.05f, 0.35f, 1.f),
			FLinearColor(1.f, 0.25f, 0.05f), FLinearColor(0.1f, 0.85f, 0.35f), FLinearColor(0.85f, 0.1f, 0.6f) };
		const int32 Indice = GetTypeHash(GetName()) % UE_ARRAY_COUNT(Colores);
		// la torre usa el color de la escuderia (por la clase del coche); el casco sigue siendo propio del piloto
		ColorEquipo = Escuderias::De(GetClass()->GetName()).Principal;
		if (UStaticMeshComponent* Casco = Cast<UStaticMeshComponent>(CascoPiloto))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialBasico, this);
			M->SetVectorParameterValue(TEXT("Color"), Colores[Indice]);
			Casco->SetMaterial(0, M);
		}
		if (UStaticMeshComponent* Visera = Cast<UStaticMeshComponent>(ViseraPiloto))
		{
			UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialBasico, this);
			M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.01f, 0.01f, 0.012f));
			Visera->SetMaterial(0, M);
		}
	}
	if (UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()))
	{
		for (int32 i = 0; i < Mov->Wheels.Num(); ++i)
		{
			RadioOriginal.Add(Mov->Wheels[i] ? Mov->Wheels[i]->WheelRadius : 35.f);
		}
		// las ruedas tienen cuerpo: una esfera por rueda, soldada al chasis, que SOLO choca con otros coches
		// (no con el suelo, para no estorbar a la suspension). Asi en un toque rueda con rueda no se atraviesan.
		static const bool bSinRuedasSolidas = FParse::Param(FCommandLine::Get(), TEXT("SinRuedasSolidas"));
		for (int32 i = 0; i < Mov->WheelSetups.Num() && !bSinRuedasSolidas; ++i)
		{
			const FName Hueso = Mov->WheelSetups[i].BoneName;
			if (GetMesh()->GetBoneIndex(Hueso) == INDEX_NONE)
			{
				continue;
			}
			const float Radio = (Mov->Wheels.IsValidIndex(i) && Mov->Wheels[i] ? Mov->Wheels[i]->WheelRadius : 35.f) * 0.86f;
			USphereComponent* Esfera = NewObject<USphereComponent>(this, *FString::Printf(TEXT("RuedaSolida%d"), i));
			Esfera->SetSphereRadius(Radio);
			Esfera->SetCollisionObjectType(ECC_Vehicle);
			Esfera->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Esfera->SetCollisionResponseToAllChannels(ECR_Ignore);
			Esfera->SetCollisionResponseToChannel(ECC_Vehicle, ECR_Block);
			Esfera->SetCollisionResponseToChannel(ECC_PhysicsBody, ECR_Block);
			Esfera->SetGenerateOverlapEvents(false);
			Esfera->SetHiddenInGame(true);
			Esfera->SetupAttachment(GetMesh());
			Esfera->SetRelativeLocation(GetMesh()->GetBoneLocation(Hueso, EBoneSpaces::ComponentSpace));
			Esfera->RegisterComponent();
			Esfera->AttachToComponent(GetMesh(), FAttachmentTransformRules(EAttachmentRule::KeepRelative, true));
		}
	}
	bPistaMojada = UCarreraGameInstance::HayLluvia(this);
	if (bPistaMojada)
	{
		// en mojado todos salen con intermedios
		Neumatico = ENeumaticoF1::Intermedio;
		NeumaticoBoxes = ENeumaticoF1::Lluvia;
	}
	AplicarAerodinamica();
	AplicarAgarre();
	CrearLuces();
	CrearAleta();
	OnActorHit.AddDynamic(this, &ACocheF1::AlChocarF1);
}

void ACocheF1::CrearAleta()
{
	if (!MallaAleta || BisagraAleta)
	{
		return;
	}
	// La aleta viene en coordenadas del coche. Como en un F1 de verdad, gira sobre su borde de salida
	// (atras y arriba): al abrir, el borde de ataque sube, la aleta queda casi plana y se abre la ranura.
	const FBox Caja = MallaAleta->GetBoundingBox();
	const FVector Eje(Caja.Min.X, 0.f, Caja.Max.Z);
	BisagraAleta = NewObject<USceneComponent>(this, TEXT("BisagraAleta"));
	BisagraAleta->SetupAttachment(GetMesh());
	BisagraAleta->SetRelativeLocation(Eje);
	BisagraAleta->RegisterComponent();
	UStaticMeshComponent* Aleta = NewObject<UStaticMeshComponent>(this, TEXT("AletaDRS"));
	Aleta->SetStaticMesh(MallaAleta);
	Aleta->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Aleta->SetGenerateOverlapEvents(false);
	Aleta->SetupAttachment(BisagraAleta);
	Aleta->SetRelativeLocation(-Eje);
	Aleta->RegisterComponent();
}

void ACocheF1::ActualizarAleta(float Dt)
{
	if (!BisagraAleta)
	{
		return;
	}
	// Pruebas: -AletaAbierta deja la aleta abierta (solo la imagen, no la aerodinamica)
	static const bool bForzar = FParse::Param(FCommandLine::Get(), TEXT("AletaAbierta"));
	const float Objetivo = (bDRSAbierto || bForzar) ? 1.f : 0.f;
	if (AperturaAleta == Objetivo)
	{
		return;
	}
	// el actuador hidraulico la abre en ~0,25 s y la cierra algo mas rapido (al frenar)
	AperturaAleta = FMath::FInterpConstantTo(AperturaAleta, Objetivo, Dt, Objetivo > AperturaAleta ? 4.f : 6.f);
	const float Suave = FMath::InterpEaseInOut(0.f, 1.f, AperturaAleta, 2.f);
	BisagraAleta->SetRelativeRotation(FRotator(AnguloAleta * Suave, 0.f, 0.f));
}

void ACocheF1::CrearLuces()
{
	const USkinnedAsset* Asset = GetMesh()->GetSkinnedAsset();
	if (!Asset || !MallaLuz || !MaterialLuz)
	{
		return;
	}
	const FBox Caja = Asset->GetBounds().GetBox();
	MatLuces = UMaterialInstanceDynamic::Create(MaterialLuz, this);
	MatLuces->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.02f, 0.01f));
	auto Crear = [this](const TCHAR* Nombre, const FVector& Pos, const FVector& TamCm)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Nombre);
		C->SetStaticMesh(MallaLuz);
		C->SetMaterial(0, MatLuces);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(false);
		C->SetupAttachment(GetMesh());
		C->SetRelativeLocation(Pos);
		C->SetRelativeScale3D(TamCm / 100.f);
		C->RegisterComponent();
		return C;
	};
	const float Atras = Caja.Min.X;
	const float Suelo = Caja.Min.Z;
	const float Alto = Caja.Max.Z - Caja.Min.Z;
	const float AnchoAleron = FMath::Min(48.f, Caja.Max.Y * 0.47f);
	// luz de lluvia: en la estructura de impacto, bajo el aleron
	LuzLluvia = Crear(TEXT("LuzLluvia"), FVector(Atras + 3.f, 0.f, Suelo + Alto * 0.42f), FVector(3.f, 13.f, 5.f));
	// LEDs verticales en el borde de salida de las derivas del aleron trasero
	LedIzquierdo = Crear(TEXT("LedIzquierdo"), FVector(Atras + 4.f, -AnchoAleron, Suelo + Alto * 0.80f), FVector(2.f, 1.5f, Alto * 0.16f));
	LedDerecho = Crear(TEXT("LedDerecho"), FVector(Atras + 4.f, AnchoAleron, Suelo + Alto * 0.80f), FVector(2.f, 1.5f, Alto * 0.16f));

	BrilloFreno = NewObject<UPointLightComponent>(this, TEXT("BrilloFreno"));
	BrilloFreno->SetupAttachment(GetMesh());
	BrilloFreno->SetRelativeLocation(FVector(Atras - 20.f, 0.f, Suelo + Alto * 0.5f));
	BrilloFreno->SetLightColor(FLinearColor(1.f, 0.05f, 0.02f));
	BrilloFreno->SetAttenuationRadius(320.f);
	BrilloFreno->SetCastShadows(false);
	BrilloFreno->SetIntensity(0.f);
	BrilloFreno->RegisterComponent();

	auto CrearEfecto = [this](const TCHAR* Nombre, UParticleSystem* Sistema, const FVector& Pos)
	{
		if (!Sistema)
		{
			return (UParticleSystemComponent*)nullptr;
		}
		UParticleSystemComponent* P = NewObject<UParticleSystemComponent>(this, Nombre);
		P->SetTemplate(Sistema);
		P->bAutoActivate = false;
		P->SetupAttachment(GetMesh());
		P->SetRelativeLocation(Pos);
		P->RegisterComponent();
		P->DeactivateSystem();
		return P;
	};
	Humo = CrearEfecto(TEXT("HumoNeumaticos"), SistemaHumo, FVector(Atras + 60.f, 0.f, Suelo + 15.f));
	if (Humo)
	{
		Humo->SetRelativeScale3D(FVector(0.6f));
	}
	Chispas = CrearEfecto(TEXT("ChispasLlanta"), SistemaChispas, FVector(0.f, 0.f, Suelo + 5.f));
	if (Chispas)
	{
		Chispas->SetRelativeScale3D(FVector(0.5f));
	}
	if (bPistaMojada)
	{
		// rueda trasera aproximada por la caja del coche (las F1 tienen las traseras casi en la cola)
		CrearSpray(FVector(Atras + 55.f, Caja.Max.Y * 0.78f, 0.f), Suelo);
	}
}

void ACocheF1::ActualizarLuces(float DeltaSeconds)
{
	if (!MatLuces)
	{
		return;
	}
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	const bool bFrenando = Mov && Mov->GetBrakeInput() > 0.1f && GetVelocidadKmh() > 3.f;
	// limitador de boxes: la luz de lluvia parpadea, como en las carreras de verdad
	// y con la pista mojada parpadea siempre, para que se vea entre el spray
	const bool bParpadeo = (bLimitadorBoxes || bPistaMojada) && FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.5f) < 0.25f;
	const float Meta = bFrenando ? 1.f : (bParpadeo ? 0.8f : 0.f);
	BrilloActual = FMath::FInterpTo(BrilloActual, Meta, DeltaSeconds, 25.f);
	// encendidas siempre un poco (posicion) y a tope al frenar
	MatLuces->SetScalarParameterValue(TEXT("Brillo"), 4.f + 90.f * BrilloActual);
	if (BrilloFreno)
	{
		BrilloFreno->SetIntensity(2500.f * BrilloActual);
	}
}

void ACocheF1::Pinchar(int32 Rueda)
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov || RuedaPinchada >= 0 || !Mov->Wheels.IsValidIndex(Rueda))
	{
		return;
	}
	RuedaPinchada = Rueda;
	// la goma se deshace: menos radio (el coche se hunde de ese lado) y casi sin agarre
	Mov->SetWheelRadius(Rueda, RadioOriginal.IsValidIndex(Rueda) ? RadioOriginal[Rueda] * 0.8f : 28.f);
	AplicarAgarre();
	if (Chispas)
	{
		const FVector PosRueda = GetMesh()->GetComponentTransform().InverseTransformPosition(
			GetMesh()->GetSocketLocation(Mov->WheelSetups[Rueda].BoneName));
		Chispas->SetRelativeLocation(FVector(PosRueda.X, PosRueda.Y, Chispas->GetRelativeLocation().Z));
	}
	UE_LOG(LogTemp, Display, TEXT("MEDIR pinchazo rueda %d en %s"), Rueda, *GetName());
}

void ACocheF1::Reparar()
{
	if (UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()))
	{
		if (RuedaPinchada >= 0 && RadioOriginal.IsValidIndex(RuedaPinchada))
		{
			Mov->SetWheelRadius(RuedaPinchada, RadioOriginal[RuedaPinchada]);
		}
	}
	RuedaPinchada = -1;
	if (Chispas)
	{
		Chispas->DeactivateSystem();
	}
}

void ACocheF1::ActualizarVibracion(float DeltaSeconds)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || bEnRepeticion)
	{
		return;
	}
	GolpeVibracion = FMath::Max(0.f, GolpeVibracion - DeltaSeconds * 3.f);   // el golpe se apaga en ~1/3 s
	const float Piano = NivelPiano * 0.55f;
	const float Derrape = NivelDerrape * 0.3f;
	const float Intensidad = FMath::Clamp(FMath::Max3(Piano, Derrape, GolpeVibracion), 0.f, 1.f);
	if (Intensidad < 0.03f)
	{
		if (HandleVibracion != 0)
		{
			PC->PlayDynamicForceFeedback(0.f, 0.f, true, true, true, true, EDynamicForceFeedbackAction::Stop, HandleVibracion);
		}
		return;
	}
	// pianos y derrapes en el motor pequeno (zumbido); los golpes tambien en el grande
	const bool bGrande = GolpeVibracion > 0.1f || Piano > 0.3f;
	HandleVibracion = PC->PlayDynamicForceFeedback(Intensidad * AjustesJuego::Get(AjustesJuego::EOpcion::Vibracion) / 10.f, 0.15f, bGrande, true, bGrande, true, EDynamicForceFeedbackAction::Start, HandleVibracion);
}

void ACocheF1::AlChocarF1(AActor* Propio, AActor* Otro, FVector Impulso, const FHitResult& Hit)
{
	// sacudida del mando segun la fuerza del golpe
	GolpeVibracion = FMath::Max(GolpeVibracion, FMath::GetMappedRangeValueClamped(FVector2D(60000.f, 500000.f), FVector2D(0.f, 1.f), Impulso.Size()));
	// golpe fuerte a mas de 120 km/h: una de cada cuatro veces revienta la rueda del lado del golpe
	if (!bPinchazos || RuedaPinchada >= 0 || VueltaActual == 0 || GetVelocidadKmh() < 120.f || Impulso.Size() < 350000.f)
	{
		return;
	}
	if (FMath::FRand() < 0.25f)
	{
		const FVector Local = GetActorTransform().InverseTransformPositionNoScale(Hit.ImpactPoint);
		// ruedas: 0 del-izq, 1 del-der, 2 tras-izq, 3 tras-der
		Pinchar((Local.X > 0.f ? 0 : 2) + (Local.Y > 0.f ? 1 : 0));
	}
}

void ACocheF1::ActualizarEfectosNeumaticos()
{
	const UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov)
	{
		return;
	}
	if (!bRuedasPackHechas)
	{
		bRuedasPackHechas = true;
		CrearRuedasPack();
	}
	ActualizarRuedasPack();
	const float Kmh = GetVelocidadKmh();
	bool bPatina = false;
	for (int32 i = 0; i < Mov->Wheels.Num(); ++i)
	{
		const FWheelStatus& E = Mov->GetWheelState(i);
		bPatina |= E.bIsSkidding || E.bIsSlipping;
	}
	// humo: gomas muy gastadas que patinan, o rueda pinchada rodando
	const bool bHumo = Kmh > 25.f && ((Desgaste > 0.8f && bPatina) || RuedaPinchada >= 0);
	if (Humo && bHumo != Humo->IsActive())
	{
		bHumo ? Humo->ActivateSystem() : Humo->DeactivateSystem();
	}
	ActualizarSpray(GetWorld()->GetDeltaSeconds());
	const bool bChispas = RuedaPinchada >= 0 && Kmh > 20.f;
	if (Chispas && bChispas != Chispas->IsActive())
	{
		bChispas ? Chispas->ActivateSystem() : Chispas->DeactivateSystem();
	}
}

float ACocheF1::GetAnguloDeriva() const
{
	const FVector V = GetVelocity();
	if (V.SizeSquared2D() < 100.f * 100.f)
	{
		return 0.f;
	}
	const float Lado = FVector::DotProduct(V, GetActorRightVector());
	const float Frente = FVector::DotProduct(V, GetActorForwardVector());
	return FMath::RadiansToDegrees(FMath::Atan2(Lado, FMath::Abs(Frente)));
}

float ACocheF1::GetFactorAgarre() const
{
	// se pierde agarre poco a poco y, pasado el 85 %, cae de golpe ("acantilado"): se nota en frenada y en curva
	const int32 C = (int32)Neumatico;
	float F = (bPistaMojada ? AgarreMojado[C] : AgarreCompuesto[C]) * (1.f - 0.34f * FMath::Pow(Desgaste, 1.5f));
	F *= FMath::Lerp(1.f, 0.78f, FMath::SmoothStep(0.85f, 1.f, Desgaste));
	return F;
}

void ACocheF1::AplicarAgarre()
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov)
	{
		return;
	}
	const float F = AgarreRuedas * GetFactorAgarre();
	// con las gomas gastadas la trasera pierde mas que la delantera: el coche se vuelve nervioso (sobreviraje)
	const float Nervio = FMath::SmoothStep(0.55f, 1.f, Desgaste);
	const float Trasera = AgarreTraseroExtra * (1.f - 0.24f * Nervio);
	for (int32 i = 0; i < Mov->Wheels.Num(); ++i)
	{
		const bool bTrasera = Mov->Wheels[i] && Mov->Wheels[i]->AxleType == EAxleType::Rear;
		float Rueda = bTrasera ? F * Trasera : F;
		if (i == RuedaPinchada)
		{
			Rueda *= 0.3f;
		}
		Mov->SetWheelFrictionMultiplier(i, Rueda);
	}
}

void ACocheF1::AplicarAerodinamica()
{
	if (UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()))
	{
		Mov->SetDragCoefficient(bDRSAbierto ? DragDRS : DragNormal);
		Mov->SetDownforceCoefficient(bDRSAbierto ? CargaDRS : CargaNormal);
	}
	// con el DRS abierto la camara se abre: sensacion de mas velocidad
	ExtraCampoVision = bDRSAbierto ? 9.f : 0.f;
}

void ACocheF1::AlternarDRS()
{
	if (bDRSAbierto)
	{
		bDRSAbierto = false;
	}
	else if (bPuedeConducir && !bEnParada && !bPistaMojada && GetVelocidadKmh() >= VelocidadMinimaDRS)
	{
		bDRSAbierto = true;
	}
	AplicarAerodinamica();
}

void ACocheF1::ElegirNeumatico(int32 Tipo)
{
	const ENeumaticoF1 N = (ENeumaticoF1)FMath::Clamp(Tipo, 0, 4);
	NeumaticoBoxes = N;
	// Antes de la salida se cambia el compuesto de salida directamente
	if (VueltaActual == 0 && GetVelocidadKmh() < 5.f)
	{
		Neumatico = N;
		Desgaste = 0.f;
		AplicarAgarre();
	}
}

float ACocheF1::GetSegundosParada() const
{
	return (bEnParada && GetWorld()) ? FMath::Max(0.f, FinParada - GetWorld()->GetTimeSeconds()) : 0.f;
}

float ACocheF1::GetSegundosDesdeParada() const
{
	return (FinUltimaParada >= 0.f && GetWorld()) ? GetWorld()->GetTimeSeconds() - FinUltimaParada : -1.f;
}

// ---------------------------------------------------------------- Parada interactiva

float ACocheF1::GetCronoParada() const
{
	return (bEnParada && GetWorld()) ? GetWorld()->GetTimeSeconds() - InicioParada : 0.f;
}

float ACocheF1::GetMarcadorParada() const
{
	if (!GetWorld())
	{
		return 0.f;
	}
	// va y viene por la barra; cada rueda un poco mas rapido
	const float Periodo = 1.25f - 0.12f * RuedaParada;
	const float t = FMath::Fmod((GetWorld()->GetTimeSeconds() - InicioMarcador) / Periodo, 2.f);
	return t < 1.f ? t : 2.f - t;
}

void ACocheF1::SiguienteRuedaParada()
{
	InicioRueda = -1.f;
	InicioMarcador = GetWorld()->GetTimeSeconds();
	ZonaParadaCentro = FMath::FRandRange(0.25f, 0.8f);
	if (EstadoRuedas.IsValidIndex(RuedaParada))
	{
		EstadoRuedas[RuedaParada] = 1;
	}
}

void ACocheF1::PulsarAccionParada()
{
	if (!IsParadaInteractiva() || !GetWorld())
	{
		return;
	}
	const float Ahora = GetWorld()->GetTimeSeconds();
	if (FaseParada == 0)
	{
		// compuesto confirmado: empiezan a cambiarse las ruedas
		FaseParada = 1;
		RuedaParada = 0;
		EmpezarCambioNeumaticos();
		SiguienteRuedaParada();
		return;
	}
	if (FaseParada == 1 && InicioRueda < 0.f && Ahora - InicioMarcador > 0.15f)
	{
		const bool bAcierto = FMath::Abs(GetMarcadorParada() - ZonaParadaCentro) <= AnchoZonaParada * 0.5f;
		DuracionRueda = bAcierto ? 0.45f : 1.4f;
		EstadoRuedas[RuedaParada] = bAcierto ? 2 : 3;
		ComentarioParada = bAcierto ? TEXT("¡PERFECTO!") : TEXT("¡TUERCA ATASCADA!  +1 s");
		TiempoComentarioParada = Ahora;
		InicioRueda = Ahora;
	}
}

void ACocheF1::ActualizarParadaInteractiva()
{
	UWorld* W = GetWorld();
	const float Ahora = W->GetTimeSeconds();
	// pruebas: -ParadaAuto pulsa solo (acierta casi siempre)
	static const bool bAuto = FParse::Param(FCommandLine::Get(), TEXT("ParadaAuto"));
	if (FaseParada == 0)
	{
		// si el jugador no confirma, el equipo pone el compuesto elegido a los 6 s
		if (Ahora - InicioParada > 6.f || (bAuto && Ahora - InicioParada > 1.5f))
		{
			PulsarAccionParada();
		}
		return;
	}
	if (FaseParada == 1)
	{
		if (InicioRueda < 0.f)
		{
			if (bAuto && FMath::Abs(GetMarcadorParada() - ZonaParadaCentro) < AnchoZonaParada * 0.3f && Ahora - InicioMarcador > 0.4f)
			{
				PulsarAccionParada();
			}
			else if (Ahora - InicioMarcador > 5.f)
			{
				// sin pulsar en 5 s: el mecanico lo hace solo, pero lento
				InicioRueda = Ahora;
				DuracionRueda = 1.6f;
				EstadoRuedas[RuedaParada] = 3;
				ComentarioParada = TEXT("¡PULSA ESPACIO EN LA ZONA VERDE!");
				TiempoComentarioParada = Ahora;
			}
			return;
		}
		ProgresoRuedas[RuedaParada] = FMath::Clamp((Ahora - InicioRueda) / DuracionRueda, 0.f, 1.f);
		if (ProgresoRuedas[RuedaParada] >= 1.f)
		{
			++RuedaParada;
			if (RuedaParada >= 4)
			{
				FaseParada = 2;
				FinParada = Ahora + 0.9f;
				int32 Perfectas = 0;
				for (int32 E : EstadoRuedas) { Perfectas += E == 2 ? 1 : 0; }
				ComentarioParada = Perfectas == 4 ? TEXT("¡PARADA PERFECTA!  ¡SAL, SAL!") : TEXT("¡LISTO!  ¡SAL, SAL!");
				TiempoComentarioParada = Ahora;
			}
			else
			{
				SiguienteRuedaParada();
			}
		}
	}
}

void ACocheF1::Tick(float DeltaSeconds)
{
	Medidor::FTramo TramoMedidor(Medidor::CochesF1);
	Super::Tick(DeltaSeconds);
	ActualizarAleta(DeltaSeconds);
	// Pruebas: -MedirRuedas escribe por fotograma la altura de cada rueda respecto al coche, la suspension y el giro
	static const bool bMedirRuedas = FParse::Param(FCommandLine::Get(), TEXT("MedirRuedas"));
	if (bMedirRuedas && !bEsBot)
	{
		if (UChaosWheeledVehicleMovementComponent* MovR = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement()))
		{
			FString L = FString::Printf(TEXT("%.3f %.0f"), GetWorld()->GetTimeSeconds(), GetVelocity().Size() * 0.036f);
			for (int32 r = 0; r < MovR->Wheels.Num() && r < 4; ++r)
			{
				const FName Hueso = MovR->WheelSetups[r].BoneName;
				const FVector Pos = GetActorTransform().InverseTransformPosition(GetMesh()->GetBoneLocation(Hueso));
				const FVector PosPack = PivotesRuedaPack.IsValidIndex(r) ? GetActorTransform().InverseTransformPosition(PivotesRuedaPack[r]->GetComponentLocation()) : Pos;
				L += FString::Printf(TEXT(" | z=%.2f zp=%.2f susp=%.2f ang=%.1f"), Pos.Z, PosPack.Z, MovR->Wheels[r]->GetSuspensionOffset(), MovR->Wheels[r]->GetRotationAngle());
			}
			const FVector Malla = GetActorTransform().InverseTransformPosition(GetMesh()->GetComponentLocation());
			L += FString::Printf(TEXT(" | malla=%.2f,%.2f,%.2f\n"), Malla.X, Malla.Y, Malla.Z);
			FFileHelper::SaveStringToFile(L, *(FPaths::ProjectSavedDir() / TEXT("ruedas.txt")), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM, &IFileManager::Get(), FILEWRITE_Append);
		}
	}
	if (bEnRepeticion)
	{
		// en la repeticion solo suenan el motor (por la velocidad grabada) y se ve el spray
		ActualizarSonido(DeltaSeconds);
		ActualizarEfectosNeumaticos();
		return;
	}

	UWorld* W = GetWorld();
	UChaosVehicleMovementComponent* Mov = GetVehicleMovementComponent();
	if (!W || !Mov)
	{
		return;
	}
	const float Kmh = GetVelocidadKmh();

	// Control de estabilidad: si la cola se va (deriva > 4 grados) se amortigua el giro sobre el eje
	// vertical, mas cuanto mas derrapa. No quita el giro normal en curva, solo evita el trompo.
	if (AyudaEstabilidad > 0.f && Kmh > 20.f && !Mov->GetHandbrakeInput())
	{
		if (FBodyInstance* Cuerpo = GetMesh()->GetBodyInstance())
		{
			const float Deriva = FMath::Abs(GetAnguloDeriva());
			const float Fuerza = FMath::Clamp((Deriva - 4.f) / 12.f, 0.f, 1.f) * 7.f * AyudaEstabilidad;
			if (Fuerza > 0.f)
			{
				const FVector Arriba = GetActorUpVector();
				const float GiroZ = FVector::DotProduct(Cuerpo->GetUnrealWorldAngularVelocityInRadians(), Arriba);
				Cuerpo->AddTorqueInRadians(-Arriba * GiroZ * Fuerza, true, true);
			}
		}
	}

	// Diagnostico: -MedirTirones registra los saltos bruscos de aceleracion del bot con dorsal 8
	static const bool bMedirTirones = FParse::Param(FCommandLine::Get(), TEXT("MedirTirones"));
	if (bMedirTirones && bEsBot && Dorsal == 8 && DeltaSeconds > 0.f)
	{
		const FVector AcelMundo = (GetVelocity() - VelTirones) / DeltaSeconds;
		VelTirones = GetVelocity();
		const FVector A = GetActorTransform().InverseTransformVectorNoScale(AcelMundo) / 981.f;
		const FVector Salto = A - AcelTirones;
		AcelTirones = A;
		const int32 Marcha = Mov->GetCurrentGear();
		if (Kmh > 30.f && (FMath::Abs(Salto.X) > 0.5f || FMath::Abs(Salto.Y) > 0.5f || FMath::Abs(Salto.Z) > 0.8f))
		{
			FString Ruedas;
			if (UChaosWheeledVehicleMovementComponent* MW = Cast<UChaosWheeledVehicleMovementComponent>(Mov))
			{
				for (int32 i = 0; i < MW->Wheels.Num(); ++i)
				{
					const FWheelStatus& E = MW->GetWheelState(i);
					Ruedas += FString::Printf(TEXT(" %c%s%s%.2f"), E.bInContact ? 'c' : 'A', E.bIsSlipping ? TEXT("s") : TEXT(""), E.bIsSkidding ? TEXT("k") : TEXT(""), E.SlipMagnitude);
				}
			}
			UE_LOG(LogTemp, Display, TEXT("TIRON dt=%.3f kmh=%.0f salto=(%.2f,%.2f,%.2f) g=(%.2f,%.2f,%.2f) marcha=%d(prev %d) rpm=%.0f gas=%.2f freno=%.2f giro=%.2f deriva=%.1f ruedas:%s"),
				DeltaSeconds, Kmh, Salto.X, Salto.Y, Salto.Z, A.X, A.Y, A.Z, Marcha, MarchaTirones, Cast<UChaosWheeledVehicleMovementComponent>(Mov) ? Cast<UChaosWheeledVehicleMovementComponent>(Mov)->GetEngineRotationSpeed() : 0.f,
				Mov->GetThrottleInput(), Mov->GetBrakeInput(), Mov->GetSteeringInput(), GetAnguloDeriva(), *Ruedas);
		}
		MarchaTirones = Marcha;
	}

	// Control de traccion propio y progresivo: el de Chaos corta y devuelve el par de golpe y, con la
	// fisica a 60 Hz, la trasera alternaba patinar / agarrar en cada fotograma (tirones al salir de curva).
	// Aqui se va quitando gas mientras patinan las traseras y se devuelve poco a poco.
	if (UChaosWheeledVehicleMovementComponent* MT = Cast<UChaosWheeledVehicleMovementComponent>(Mov))
	{
		float Patina = 0.f;
		for (int32 i = 0; i < MT->Wheels.Num(); ++i)
		{
			if (MT->Wheels[i] && MT->Wheels[i]->AxleType == EAxleType::Rear)
			{
				const FWheelStatus& E = MT->GetWheelState(i);
				if (E.bInContact && E.bIsSlipping)
				{
					Patina = FMath::Max(Patina, FMath::Clamp(E.SlipMagnitude / 400.f, 0.f, 1.f));
				}
			}
		}
		const float Objetivo = Mov->GetCurrentGear() > 0 ? 1.f - 0.45f * FMath::Sqrt(Patina) : 1.f;
		FactorTraccion = FMath::FInterpTo(FactorTraccion, Objetivo, DeltaSeconds, Objetivo < FactorTraccion ? 14.f : 3.f);
		AplicarPedales();
	}

	// El DRS se cierra al frenar o si se va demasiado lento
	if (bDRSAbierto && (Mov->GetBrakeInput() > 0.1f || Kmh < VelocidadMinimaDRS - 20.f || !bPuedeConducir))
	{
		bDRSAbierto = false;
		AplicarAerodinamica();
	}

	// Desgaste: por distancia, mas en curva (volante girado) y patinando con el freno de mano
	if (!bEnParada && VueltaActual > 0)
	{
		const float Km = Kmh * DeltaSeconds / 3600.f;
		float Factor = 1.f + 0.8f * FMath::Abs(Mov->GetSteeringInput());
		if (Mov->GetHandbrakeInput())
		{
			Factor += 2.f;
		}
		// pruebas: -DesgasteX=10 gasta las gomas 10 veces mas rapido
		static float Multiplicador = [] { float M = 1.f; FParse::Value(FCommandLine::Get(), TEXT("DesgasteX="), M); return M; }();
		Desgaste = FMath::Min(1.f, Desgaste + Km * (bPistaMojada ? DesgasteMojado : DesgastePorKm)[(int32)Neumatico] * Factor * Multiplicador);
	}
	if (W->GetTimeSeconds() >= ProximoAgarre)
	{
		ProximoAgarre = W->GetTimeSeconds() + 0.25f;
		AplicarAgarre();
	}

	// Limitador en el carril de boxes; con un pinchazo no pasa de 150 km/h
	if (const ACarreraGameMode* GM = W->GetAuthGameMode<ACarreraGameMode>())
	{
		bLimitadorBoxes = GM->EstaEnCarrilBoxes(GetActorLocation());
		LimiteVelocidadKmh = bLimitadorBoxes ? GM->LimiteBoxesKmh : (RuedaPinchada >= 0 ? 150.f : 0.f);
		// safety car: no se puede pasar del ritmo que marca la fila
		const float LimiteSC = GM->GetLimiteSafetyCarKmh(this);
		if (LimiteSC > 0.f && !bLimitadorBoxes)
		{
			LimiteVelocidadKmh = LimiteVelocidadKmh > 0.f ? FMath::Min(LimiteVelocidadKmh, LimiteSC) : LimiteSC;
		}
	}

	// Neumaticos destrozados: cada segundo pueden reventar (mas las traseras)
	if (bPinchazos && RuedaPinchada < 0 && Desgaste >= 0.97f && Kmh > 60.f && W->GetTimeSeconds() >= ProximaTiradaPinchazo)
	{
		ProximaTiradaPinchazo = W->GetTimeSeconds() + 1.f;
		if (FMath::FRand() < 0.1f)
		{
			Pinchar(FMath::RandRange(0, 9) < 7 ? FMath::RandRange(2, 3) : FMath::RandRange(0, 1));
		}
	}
	ActualizarLuces(DeltaSeconds);
	ActualizarEfectosNeumaticos();
	ActualizarSonido(DeltaSeconds);

	// Prueba: -DRSAuto abre el DRS del jugador en cuanto se puede (para revisar el efecto)
	static const bool bDRSAuto = FParse::Param(FCommandLine::Get(), TEXT("DRSAuto"));
	if (bDRSAuto && !bEsBot && !bDRSAbierto && Kmh > VelocidadMinimaDRS + 20.f)
	{
		AlternarDRS();
	}

	// Parada en boxes: detenerse dentro de la zona marcada
	// Prueba: -PruebaParada hace una parada (con su animacion) a los 7 s, sin tener que llegar a boxes
	static const bool bPruebaParada = FParse::Param(FCommandLine::Get(), TEXT("PruebaParada"));
	const bool bForzarParada = bPruebaParada && !bEsBot && NumeroParadas == 0 && W->GetTimeSeconds() > 7.f && Kmh < 8.f;
	if (bPruebaParada && !bEsBot && NumeroParadas == 0 && !bEnParada)
	{
		Desgaste = FMath::Max(Desgaste, 0.9f);   // llega a la parada con las gomas gastadas (prueba de avisos)
	}
	// con -PilotoBoxes el coche aparece ya en el carril sin cruzar meta: se permite parar en la vuelta 0
	static const bool bPilotoPrueba = FParse::Param(FCommandLine::Get(), TEXT("PilotoBoxes"));
	// no repetir la parada hasta que el coche salga del cuadro de boxes
	if (!bEnZonaBoxes)
	{
		bParadaHechaEnZona = false;
	}
	if (!bEnParada && !bParadaHechaEnZona && (bForzarParada || (bEnZonaBoxes && (bPuedeConducir || bPilotoPrueba) && !bCarreraTerminada
		&& (VueltaActual > 0 || bPilotoPrueba) && Kmh < 8.f)))
	{
		bEnParada = true;
		bParadaHechaEnZona = true;
		InicioParada = W->GetTimeSeconds();
		SetPuedeConducir(false);
		bDRSAbierto = false;
		AplicarAerodinamica();
		// el jugador hace el cambio el mismo; los bots, automatico
		bParadaInteractiva = !bEsBot;
		if (bParadaInteractiva)
		{
			FaseParada = 0;
			RuedaParada = 0;
			EstadoRuedas.Init(0, 4);
			ProgresoRuedas.Init(0.f, 4);
			FinParada = W->GetTimeSeconds() + 1000.f;   // termina cuando acaben las 4 ruedas
			ComentarioParada = TEXT("");
		}
		else
		{
			FinParada = W->GetTimeSeconds() + DuracionParada;
			EmpezarCambioNeumaticos();
		}
	}
	if (bEnParada)
	{
		if (bParadaInteractiva)
		{
			ActualizarParadaInteractiva();
		}
		ActualizarCambioNeumaticos();
	}
	if (bEnParada && W->GetTimeSeconds() >= FinParada)
	{
		bEnParada = false;
		UltimoTiempoParada = W->GetTimeSeconds() - InicioParada;
		TerminarCambioNeumaticos();
		Neumatico = NeumaticoBoxes;
		Desgaste = 0.f;
		Reparar();
		++NumeroParadas;
		FinUltimaParada = W->GetTimeSeconds();
		AplicarAgarre();
		SetPuedeConducir(true);
	}
}

// ---------------------------------------------------------------- Sonido del motor

UAudioComponent* ACocheF1::CrearAudio(USoundBase* Sonido, float Distancia)
{
	if (!Sonido)
	{
		return nullptr;
	}
	UAudioComponent* A = NewObject<UAudioComponent>(this);
	A->SetupAttachment(GetMesh());
	A->SetSound(Sonido);
	A->bAutoActivate = false;
	// el jugador se oye "en la cabeza" (2D); los rivales en 3D, con caida natural por distancia
	A->bAllowSpatialization = bEsBot;
	if (bEsBot)
	{
		A->bOverrideAttenuation = true;
		A->AttenuationOverrides.bAttenuate = true;
		A->AttenuationOverrides.bSpatialize = true;
		A->AttenuationOverrides.AttenuationShape = EAttenuationShape::Sphere;
		A->AttenuationOverrides.AttenuationShapeExtents = FVector(400.f);
		A->AttenuationOverrides.FalloffDistance = Distancia;
		A->AttenuationOverrides.DistanceAlgorithm = EAttenuationDistanceModel::NaturalSound;
	}
	A->RegisterComponent();
	return A;
}

void ACocheF1::ActualizarSonido(float DeltaSeconds)
{
	static const bool bSinSonido = FParse::Param(FCommandLine::Get(), TEXT("SinSonidoMotor"));
	if (bSinSonido || !GetWorld() || GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	if (CapasMotor.Num() == 0)
	{
		// se crean en el primer fotograma: para entonces ya se sabe si el coche es de un bot (sonido 3D) o del jugador
		// no todos los coches suenan igual: algunos equipos llevan el otro motor de las grabaciones
		const FString Clase = GetClass()->GetName();
		if (SonidosMotorV10.Num() == 3 && (Clase.Contains(TEXT("Ferrari")) || Clase.Contains(TEXT("McLaren")) || Clase.Contains(TEXT("Alpine"))
			|| Clase.Contains(TEXT("AMR23"))))
		{
			SonidosMotor = SonidosMotorV10;
		}
		for (USoundBase* S : SonidosMotor)
		{
			if (!S)
			{
				return;
			}
		}
		if (SonidoFreno)
		{
			AudioFreno = CrearAudio(SonidoFreno, 3000.f);
			if (AudioFreno)
			{
				AudioFreno->SetVolumeMultiplier(0.f);
				AudioFreno->Play(FMath::FRandRange(0.f, 2.f));
			}
		}
		for (int32 i = 0; i < SonidosMotor.Num(); ++i)
		{
			UAudioComponent* A = CrearAudio(SonidosMotor[i], 7000.f);
			A->SetVolumeMultiplier(0.f);
			A->Play(FMath::FRandRange(0.f, 0.9f));   // cada coche empieza el bucle en un punto distinto: sin "eco" entre coches
			CapasMotor.Add(A);
		}
		AudioDerrape = CrearAudio(SonidoDerrape, 4500.f);
		AudioPiano = CrearAudio(SonidoPiano, 2500.f);
		for (UAudioComponent* A : { AudioDerrape.Get(), AudioPiano.Get() })
		{
			if (A)
			{
				A->SetVolumeMultiplier(0.f);
				A->Play(FMath::FRandRange(0.f, 1.5f));
			}
		}
	}

	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	float Rpm = Mov ? Mov->GetEngineRotationSpeed() : 4000.f;
	float Gas = Mov ? Mov->GetThrottleInput() : 0.f;
	if (bEnRepeticion)
	{
		// sin fisica no hay rpm: se imitan por la velocidad (cada marcha sube de 8.500 a 12.000)
		const float K = KmhRepeticion;
		Rpm = K < 5.f ? 0.f : 8500.f + 3500.f * FMath::Frac(K / 45.f);
		Gas = K > 5.f ? 1.f : 0.f;
	}
	GasSonido = FMath::FInterpTo(GasSonido, Gas, DeltaSeconds, 10.f);

	// ---- cambios de marcha: corte de encendido al subir (bajon breve + chasquido real), golpe de gas al reducir
	const int32 Marcha = Mov && !bEnRepeticion ? Mov->GetCurrentGear() : 0;
	if (Marcha != MarchaSonido)
	{
		if (Marcha > MarchaSonido && MarchaSonido >= 1)
		{
			CorteCambio = 0.09f;
			SonidoSuelto(SonidosCambio, 0.55f, 4000.f);
		}
		else if (Marcha < MarchaSonido && Marcha >= 1)
		{
			SonidoSuelto(SonidosReduccion, 0.6f, 4000.f);
		}
		MarchaSonido = Marcha;
	}
	CorteCambio = FMath::Max(0.f, CorteCambio - DeltaSeconds);
	const float FactorCorte = CorteCambio > 0.f ? 0.35f : 1.f;

	// ---- petardeos del escape: gas levantado con el motor alto de vueltas
	if (Gas < 0.1f && Rpm > 8500.f && GetWorld()->GetTimeSeconds() >= ProximoPetardeo)
	{
		ProximoPetardeo = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.35f, 1.4f);
		if (FMath::FRand() < 0.6f)
		{
			SonidoSuelto(SonidosPetardeo, 0.45f, 3500.f);
		}
	}
	const float F = FMath::Clamp((Rpm - 4000.f) / 9000.f, 0.f, 1.f);

	// mezcla por rpm (potencia constante) y afinado de cada capa respecto a sus rpm de grabacion
	const float WBajo = 1.f - FMath::SmoothStep(0.12f, 0.48f, F);
	const float WAlto = FMath::SmoothStep(0.5f, 0.88f, F);
	const float WMedio = FMath::Max(0.f, 1.f - WBajo - WAlto);
	const float Pesos[] = { FMath::Sqrt(WBajo), FMath::Sqrt(WMedio), FMath::Sqrt(WAlto) };
	static const float RpmGrabacion[] = { 6200.f, 9200.f, 12000.f };

	// efecto Doppler en los coches que se oyen en 3D (pasadas de los rivales)
	float Doppler = 1.f;
	if (bEsBot)
	{
		if (const APlayerController* PC = GetWorld()->GetFirstPlayerController())
		{
			if (PC->PlayerCameraManager)
			{
				const FVector Oyente = PC->PlayerCameraManager->GetCameraLocation();
				const FVector Hacia = (Oyente - GetActorLocation()).GetSafeNormal();
				const FVector VelOyente = PC->GetPawn() ? PC->GetPawn()->GetVelocity() : FVector::ZeroVector;
				const float C = 34300.f;
				const float Vs = FVector::DotProduct(GetVelocity(), Hacia);
				const float Vo = FVector::DotProduct(VelOyente, -Hacia);
				Doppler = FMath::Clamp((C + Vo) / FMath::Max(1000.f, C - Vs), 0.7f, 1.4f);
			}
		}
	}
	const float Volumen = (bEsBot ? 1.f : 0.55f) * (0.5f + 0.5f * GasSonido) * (bPuedeConducir || bEsBot ? 1.f : 0.8f)
		* (bEnRepeticion && KmhRepeticion < 5.f ? 0.f : 1.f);
	for (int32 i = 0; i < CapasMotor.Num(); ++i)
	{
		if (UAudioComponent* A = CapasMotor[i])
		{
			// con el gas a fondo predomina la capa alta (mas aspera); al soltar, el motor suena mas apagado
			const float Extra = i == 2 ? (0.75f + 0.25f * GasSonido) : 1.f;
			A->SetVolumeMultiplier(Volumen * Pesos[i] * Extra * FactorCorte * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenMotor));
			A->SetPitchMultiplier(FMath::Clamp(Rpm / RpmGrabacion[i], 0.45f, 1.9f) * Doppler);
		}
	}

	// ---- chirrido: coche cruzado (deriva) o ruedas arrastrando (bloqueo / patinazo lateral)
	const float Kmh = GetVelocidadKmh();
	float Arrastre = 0.f;
	float Vibra = 0.f;
	if (Mov)
	{
		SuspensionAntes.SetNum(Mov->Wheels.Num());
		for (int32 i = 0; i < Mov->Wheels.Num(); ++i)
		{
			const FWheelStatus& E = Mov->GetWheelState(i);
			Arrastre = FMath::Max(Arrastre, E.SkidMagnitude);
			// pianos y baches: la suspension sube y baja muy deprisa
			const float Susp = E.NormalizedSuspensionLength;
			if (E.bInContact && DeltaSeconds > 0.f)
			{
				Vibra += FMath::Abs(Susp - SuspensionAntes[i]) / DeltaSeconds;
			}
			SuspensionAntes[i] = Susp;
		}
	}
	const float Rodando = FMath::SmoothStep(25.f, 70.f, Kmh);
	float Derrape = FMath::Max(FMath::SmoothStep(4.f, 13.f, FMath::Abs(GetAnguloDeriva())), FMath::SmoothStep(160.f, 650.f, Arrastre)) * Rodando;
	if (bPistaMojada)
	{
		Derrape *= 0.25f;   // en mojado las gomas apenas chillan
	}
	NivelDerrape = FMath::FInterpTo(NivelDerrape, Derrape, DeltaSeconds, 8.f);
	if (AudioDerrape)
	{
		AudioDerrape->SetVolumeMultiplier(NivelDerrape * (bEsBot ? 0.9f : 0.45f) * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos));
		AudioDerrape->SetPitchMultiplier((0.85f + 0.3f * NivelDerrape) * Doppler);
	}
	// ---- frenada: rumor de discos y aire, mas fuerte cuanto mas deprisa y mas se pisa el freno
	const float Freno = Mov && !bEnRepeticion ? Mov->GetBrakeInput() : 0.f;
	const float Decel = DeltaSeconds > 0.f ? FMath::Max(0.f, (KmhSonidoAntes - Kmh) / DeltaSeconds) : 0.f;   // km/h por segundo
	KmhSonidoAntes = Kmh;
	const float ObjFreno = Freno * FMath::SmoothStep(40.f, 220.f, Kmh) * (0.4f + 0.6f * FMath::SmoothStep(10.f, 60.f, Decel));
	NivelFreno = FMath::FInterpTo(NivelFreno, ObjFreno, DeltaSeconds, 9.f);
	if (AudioFreno)
	{
		AudioFreno->SetVolumeMultiplier(NivelFreno * (bEsBot ? 0.6f : 0.4f) * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos));
		AudioFreno->SetPitchMultiplier((0.8f + 0.4f * FMath::Clamp(Kmh / 300.f, 0.f, 1.f)) * Doppler);
	}
	VibracionSuelo = FMath::FInterpTo(VibracionSuelo, Vibra, DeltaSeconds, 12.f);
	const float Piano = FMath::SmoothStep(3.6f, 6.5f, VibracionSuelo) * FMath::SmoothStep(30.f, 80.f, Kmh);
	NivelPiano = FMath::FInterpTo(NivelPiano, Piano, DeltaSeconds, 14.f);
	if (AudioPiano)
	{
		AudioPiano->SetVolumeMultiplier(NivelPiano * (bEsBot ? 0.7f : 0.6f) * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos));
		AudioPiano->SetPitchMultiplier(FMath::Clamp(Kmh / 180.f, 0.6f, 1.6f));
	}
	static const bool bMedirSonido = FParse::Param(FCommandLine::Get(), TEXT("MedirSonido"));
	static TWeakObjectPtr<ACocheF1> CocheMedido;   // se mide un bot (el jugador no conduce en las pruebas)
	if (bMedirSonido && bEsBot && !CocheMedido.IsValid()) { CocheMedido = this; }
	// temblor de camara: segunda diferencia de la distancia camara-coche (en cm por fotograma)
	static float DistA = 0.f, DistB = 0.f, SumaTemblor = 0.f;
	static int32 NTemblor = 0;
	if (bMedirSonido && CocheMedido.Get() == this && Camara)
	{
		const float D = GetActorTransform().InverseTransformPosition(Camara->GetComponentLocation()).X;
		SumaTemblor += FMath::Abs(D - 2.f * DistA + DistB);
		++NTemblor;
		DistB = DistA;
		DistA = D;
	}
	if (bMedirSonido && CocheMedido.Get() == this && GFrameCounter % 15 == 0)
	{
		const float Temblor = NTemblor > 0 ? SumaTemblor / NTemblor : 0.f;
		SumaTemblor = 0.f;
		NTemblor = 0;
		UPrimitiveComponent* Cuerpo = Cast<UPrimitiveComponent>(GetRootComponent());
		const FVector Local = Cuerpo ? GetActorTransform().InverseTransformVectorNoScale(Cuerpo->GetPhysicsAngularVelocityInDegrees()) : FVector::ZeroVector;
		const float VelZ = Cuerpo ? Cuerpo->GetPhysicsLinearVelocity().Z : 0.f;
		UE_LOG(LogTemp, Display, TEXT("SONIDO kmh=%.0f deriva=%.1f arrastre=%.0f vibra=%.2f derrape=%.2f piano=%.2f cabeceo=%.1f balanceo=%.1f velz=%.1f temblor=%.2f"),
			Kmh, GetAnguloDeriva(), Arrastre, VibracionSuelo, NivelDerrape, NivelPiano, Local.Y, Local.X, VelZ, Temblor);
	}

	ActualizarVibracion(DeltaSeconds);

	// ---- pistola de boxes: cuatro aprietes seguidos (una por rueda)
	if (PistolazosPendientes > 0 && GetWorld()->GetTimeSeconds() >= ProximoPistolazo && SonidoPistola)
	{
		--PistolazosPendientes;
		ProximoPistolazo = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.12f, 0.3f);
		if (bEsBot)
		{
			if (UAudioComponent* A = CrearAudio(SonidoPistola, 3000.f))
			{
				A->bAutoDestroy = true;
				A->SetPitchMultiplier(FMath::FRandRange(0.94f, 1.08f));
				A->Play();
			}
		}
		else
		{
			UGameplayStatics::PlaySound2D(this, SonidoPistola, 0.8f * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos), FMath::FRandRange(0.94f, 1.08f));
		}
	}
}

void ACocheF1::SonidoSuelto(const TArray<TObjectPtr<USoundBase>>& Lista, float Volumen, float Distancia)
{
	if (Lista.Num() == 0)
	{
		return;
	}
	// variante al azar y algo de tono distinto cada vez: nunca suena dos veces igual
	USoundBase* S = Lista[FMath::RandRange(0, Lista.Num() - 1)];
	const float Tono = FMath::FRandRange(0.92f, 1.1f);
	if (bEsBot)
	{
		if (UAudioComponent* A = CrearAudio(S, Distancia))
		{
			A->bAutoDestroy = true;
			A->SetVolumeMultiplier(Volumen * 1.6f * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos));
			A->SetPitchMultiplier(Tono);
			A->Play();
		}
	}
	else
	{
		UGameplayStatics::PlaySound2D(this, S, Volumen * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos), Tono);
	}
}

// ---------------------------------------------------------------- Animacion del cambio de neumaticos

void ACocheF1::CrearPiezasCambio()
{
	if (PivotesCambio.Num() > 0 || !MallaCilindro || !MaterialBasico)
	{
		return;
	}
	// Secciones de la malla que solo usan huesos de rueda: son las que se ocultan durante el cambio
	MaterialesRueda.Reset();
	if (const FSkeletalMeshRenderData* Datos = GetMesh()->GetSkinnedAsset() ? GetMesh()->GetSkinnedAsset()->GetResourceForRendering() : nullptr)
	{
		if (Datos->LODRenderData.Num() > 0)
		{
			const int32 HuesoRaiz = 0;
			TSet<int32> Mezcladas;
			for (const FSkelMeshRenderSection& Sec : Datos->LODRenderData[0].RenderSections)
			{
				if (Sec.BoneMap.Contains(HuesoRaiz) || Sec.BoneMap.Num() == 0)
				{
					Mezcladas.Add(Sec.MaterialIndex);
				}
			}
			for (const FSkelMeshRenderSection& Sec : Datos->LODRenderData[0].RenderSections)
			{
				if (!Mezcladas.Contains(Sec.MaterialIndex))
				{
					MaterialesRueda.AddUnique(Sec.MaterialIndex);
				}
			}
		}
	}
	UMaterialInstanceDynamic* MatGoma = UMaterialInstanceDynamic::Create(MaterialBasico, this);
	MatGoma->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.018f, 0.018f, 0.02f));
	UMaterialInstanceDynamic* MatLlanta = UMaterialInstanceDynamic::Create(MaterialBasico, this);
	MatLlanta->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.09f, 0.09f, 0.1f));
	for (int32 i = 0; i < 8; ++i)
	{
		USceneComponent* Pivote = NewObject<USceneComponent>(this);
		Pivote->SetupAttachment(GetMesh());
		Pivote->RegisterComponent();
		auto Pieza = [&](UMaterialInterface* Mat)
		{
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(MallaCilindro);
			C->SetMaterial(0, Mat);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetupAttachment(Pivote);
			C->RegisterComponent();
			return C;
		};
		UMaterialInstanceDynamic* MatBanda = UMaterialInstanceDynamic::Create(MaterialBasico, this);
		Pieza(MatGoma);      // goma
		Pieza(MatBanda);     // banda del compuesto en el flanco
		Pieza(MatLlanta);    // llanta
		Pivote->SetVisibility(false, true);
		PivotesCambio.Add(Pivote);
		MatsBanda.Add(MatBanda);
	}
}

void ACocheF1::EmpezarCambioNeumaticos()
{
	PistolazosPendientes = 4;
	ProximoPistolazo = GetWorld() ? GetWorld()->GetTimeSeconds() + 0.35f : 0.f;
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov || Mov->WheelSetups.Num() < 4)
	{
		return;
	}
	CrearPiezasCambio();
	if (PivotesCambio.Num() < 8)
	{
		return;
	}
	PosRuedasParada.Reset();
	LadoRuedas.Reset();
	for (int32 r = 0; r < 4; ++r)
	{
		const FName Hueso = Mov->WheelSetups[r].BoneName;
		const FVector Pos = GetMesh()->GetBoneLocation(Hueso, EBoneSpaces::ComponentSpace);
		PosRuedasParada.Add(Pos);
		LadoRuedas.Add(Pos.Y >= 0.f ? 1.f : -1.f);
		const float Radio = RadioOriginal.IsValidIndex(r) ? RadioOriginal[r] : 35.f;
		const float Ancho = Pos.X > 0.f ? 30.f : 38.f;  // delanteras mas estrechas
		for (int32 k = 0; k < 2; ++k)
		{
			USceneComponent* Pivote = PivotesCambio[r * 2 + k];
			MatsBanda[r * 2 + k]->SetVectorParameterValue(TEXT("Color"), ColorNeumatico(k == 0 ? Neumatico : NeumaticoBoxes));
			TArray<USceneComponent*> Hijos;
			Pivote->GetChildrenComponents(false, Hijos);
			const float Fuera = LadoRuedas[r];
			// cilindro de 100 x 100 cm con el eje en Z: se gira para que el eje quede en Y (eje de la rueda)
			const FRotator Eje(0.f, 0.f, 90.f);
			if (Hijos.Num() >= 3)
			{
				Hijos[0]->SetRelativeLocationAndRotation(FVector::ZeroVector, Eje);
				Hijos[0]->SetRelativeScale3D(FVector(Radio * 2.f / 100.f, Radio * 2.f / 100.f, Ancho / 100.f));
				Hijos[1]->SetRelativeLocationAndRotation(FVector(0.f, Fuera * (Ancho * 0.5f + 0.4f), 0.f), Eje);
				Hijos[1]->SetRelativeScale3D(FVector(Radio * 1.72f / 100.f, Radio * 1.72f / 100.f, 0.01f));
				Hijos[2]->SetRelativeLocationAndRotation(FVector(0.f, Fuera * (Ancho * 0.5f + 1.f), 0.f), Eje);
				Hijos[2]->SetRelativeScale3D(FVector(Radio * 1.4f / 100.f, Radio * 1.4f / 100.f, 0.012f));
			}
		}
	}
	bAnimCambio = true;
	UE_LOG(LogTemp, Display, TEXT("MEDIR cambio neumaticos %s: piezas=%d materiales rueda=%d rueda0=%s (%s) rueda2=%s"), *GetName(), PivotesCambio.Num(), MaterialesRueda.Num(),
		*PosRuedasParada[0].ToString(), *Mov->WheelSetups[0].BoneName.ToString(), *PosRuedasParada[2].ToString());
	ActualizarCambioNeumaticos();
}

void ACocheF1::ActualizarCambioNeumaticos()
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!bAnimCambio || !Mov || PosRuedasParada.Num() < 4)
	{
		return;
	}
	if (bParadaInteractiva)
	{
		// cada rueda segun su propio progreso: la vieja sale (0..0.45) y la nueva entra (0.5..1)
		SetRuedasVisibles(false);
		for (int32 r = 0; r < 4; ++r)
		{
			const float p = ProgresoRuedas.IsValidIndex(r) ? ProgresoRuedas[r] : 0.f;
			const FVector Fuera(0.f, LadoRuedas[r], 0.f);
			USceneComponent* Vieja = PivotesCambio[r * 2];
			const float aV = FMath::Clamp(p / 0.45f, 0.f, 1.f);
			Vieja->SetVisibility(p < 0.45f, true);
			Vieja->SetRelativeLocation(PosRuedasParada[r] + Fuera * FMath::InterpEaseIn(0.f, 130.f, aV, 2.f) - FVector(0.f, 0.f, 4.f * aV));
			USceneComponent* Nueva = PivotesCambio[r * 2 + 1];
			const float aN = FMath::Clamp((p - 0.5f) / 0.5f, 0.f, 1.f);
			Nueva->SetVisibility(p >= 0.5f, true);
			Nueva->SetRelativeLocation(PosRuedasParada[r] + Fuera * FMath::InterpEaseOut(130.f, 0.f, aN, 2.f));
		}
		return;
	}
	// tiempo normalizado de la parada (0..1); cada rueda va un pelin desfasada
	const float T = FMath::Clamp(1.f - GetSegundosParada() / FMath::Max(DuracionParada, 0.1f), 0.f, 1.f);
	// las ruedas de verdad desaparecen mientras se cambian (las 4 a la vez, como en la F1)
	SetRuedasVisibles(!(T >= 0.08f && T < 0.78f));
	for (int32 r = 0; r < 4; ++r)
	{
		const float t = T - 0.025f * r;
		const FVector Fuera(0.f, LadoRuedas[r], 0.f);
		// rueda vieja: sale de lado y se aleja
		USceneComponent* Vieja = PivotesCambio[r * 2];
		const float aV = FMath::Clamp((t - 0.08f) / 0.25f, 0.f, 1.f);
		Vieja->SetVisibility(t >= 0.08f && t < 0.36f, true);
		Vieja->SetRelativeLocation(PosRuedasParada[r] + Fuera * FMath::InterpEaseIn(0.f, 130.f, aV, 2.f) - FVector(0.f, 0.f, 4.f * aV));
		// rueda nueva: entra desde fuera y encaja
		USceneComponent* Nueva = PivotesCambio[r * 2 + 1];
		const float aN = FMath::Clamp((t - 0.38f) / 0.32f, 0.f, 1.f);
		Nueva->SetVisibility(t >= 0.38f && T < 0.78f, true);
		Nueva->SetRelativeLocation(PosRuedasParada[r] + Fuera * FMath::InterpEaseOut(130.f, 0.f, aN, 2.f));
	}
}

void ACocheF1::CrearRuedasPack()
{
	static const bool bSinPack = FParse::Param(FCommandLine::Get(), TEXT("RuedasOriginales"));
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (bSinPack || MallasRuedaPack.Num() < 5 || !Mov || Mov->WheelSetups.Num() < 4)
	{
		return;
	}
	CrearPiezasCambio();   // calcula MaterialesRueda (secciones de la malla que son solo rueda)
	// Sin secciones de rueda separadas (AMR23): se esconden los vertices de los huesos de rueda
	bOcultarPorHueso = MaterialesRueda.Num() == 0;
	// centro de la rueda en el pack y su radio (eje en X, cara exterior hacia +X). Se toma de la caja de la
	// cubierta, que es simetrica: si el centro no cae justo en el eje, la rueda gira descentrada y "vibra"
	FVector CentroPack(-1.5f, 90.9f, 29.f);
	float RadioPack = 35.9f;
	if (MallasRuedaPack[0])
	{
		const FBox Caja = MallasRuedaPack[0]->GetBoundingBox();
		const FVector Medido = Caja.GetCenter();
		UE_LOG(LogTemp, Display, TEXT("Ruedas del pack: centro fijo %s, medido %s, radio %.2f/%.2f"), *CentroPack.ToString(), *Medido.ToString(),
			RadioPack, 0.5f * FMath::Max(Caja.GetSize().Y, Caja.GetSize().Z));
		CentroPack.Y = Medido.Y;
		CentroPack.Z = Medido.Z;
		RadioPack = 0.5f * FMath::Max(Caja.GetSize().Y, Caja.GetSize().Z);
	}
	// los rivales llevan solo cubierta, llanta y freno (menos piezas en pantalla)
	const int32 NumPiezas = bEsBot ? 4 : 5;
	for (int32 r = 0; r < 4; ++r)
	{
		const FName Hueso = Mov->WheelSetups[r].BoneName;
		const FVector Pos = GetMesh()->GetBoneLocation(Hueso, EBoneSpaces::ComponentSpace);
		const float Radio = RadioOriginal.IsValidIndex(r) ? RadioOriginal[r] : 35.f;
		const float S = Radio / RadioPack;
		const float Ancho = Pos.X < 0.f ? 1.22f : 1.f;   // las traseras son mas anchas
		const float Giro = Pos.Y >= 0.f ? 90.f : -90.f;   // la cara exterior del pack mira hacia fuera
		// enganchada al hueso de la rueda: sigue la animacion (giro, direccion y suspension) en el mismo
		// fotograma, sin el retraso de colocarla a mano en cada tick (las ruedas temblaban a mas de 40 km/h)
		// pivote colgado de la malla: UGiroRuedasF1 lo coloca en cada fotograma despues de la animacion con la posicion
		// del hueso (suspension) y la direccion, pero con un giro visual propio. Con el giro real (unos 130 grados por
		// fotograma a 160 km/h) la llanta parecia saltar y el desenfoque de movimiento deformaba la cubierta.
		USceneComponent* Pivote = NewObject<USceneComponent>(this);
		Pivote->SetupAttachment(GetMesh());
		Pivote->SetUsingAbsoluteScale(true);
		Pivote->RegisterComponent();
		Pivote->SetWorldScale3D(FVector::OneVector);
		Pivote->SetRelativeLocation(Pos);
		HuesosRuedaPack.Add(Hueso);
		GiroVisual.Add(0.f);
		const FRotator Rot(0.f, Giro, 0.f);
		const FVector Escala(S * Ancho, S, S);
		for (int32 p = 0; p < NumPiezas; ++p)
		{
			if (bEsBot && p == 2)
			{
				continue;   // sin buje en los rivales
			}
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
			C->SetStaticMesh(MallasRuedaPack[p]);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetupAttachment(Pivote);
			C->SetRelativeRotation(Rot);
			C->SetRelativeScale3D(Escala);
			C->SetRelativeLocation(Rot.RotateVector(-CentroPack * Escala));
			C->bCastDynamicShadow = p < 2;
			C->RegisterComponent();
			if (p == 0)
			{
				CubiertasPack.Add(C);
			}
		}
		PivotesRuedaPack.Add(Pivote);
	}
	GiroRuedas = NewObject<UGiroRuedasF1>(this);
	GiroRuedas->RegisterComponent();
	GiroRuedas->AddTickPrerequisiteComponent(GetMesh());
	if (bOcultarPorHueso)
	{
		for (int32 r = 0; r < 4; ++r)
		{
			GetMesh()->HideBoneByName(Mov->WheelSetups[r].BoneName, EPhysBodyOp::PBO_None);
		}
		UE_LOG(LogTemp, Display, TEXT("Ruedas del pack: %s sin secciones de rueda, se ocultan los huesos de rueda"), *GetClass()->GetName());
	}
	// las ruedas del modelo se esconden para siempre (las del pack las sustituyen y quedan visibles)
	SetRuedasVisibles(true);
	CompuestoPintado = -1;
	ActualizarRuedasPack();
}

void ACocheF1::ActualizarRuedasPack()
{
	if (PivotesRuedaPack.Num() < 4)
	{
		return;
	}
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov || Mov->WheelSetups.Num() < 4)
	{
		return;
	}
	const int32 Compuesto = (int32)Neumatico;
	if (Compuesto != CompuestoPintado && MatsCompuestoPack.IsValidIndex(Compuesto) && MatsCompuestoPack[Compuesto])
	{
		CompuestoPintado = Compuesto;
		for (UStaticMeshComponent* C : CubiertasPack)
		{
			if (C)
			{
				C->SetMaterial(0, MatsCompuestoPack[Compuesto]);
			}
		}
	}
}

void ACocheF1::SetRuedasVisibles(bool bVisibles)
{
	if (PivotesRuedaPack.Num() > 0)
	{
		// con las ruedas del pack: las del modelo siempre ocultas; se esconden o muestran las del pack
		for (USceneComponent* P : PivotesRuedaPack)
		{
			if (P)
			{
				P->SetVisibility(bVisibles, true);
			}
		}
		if (bRuedasOcultas)
		{
			return;
		}
		bVisibles = false;
	}
	if (bRuedasOcultas == !bVisibles || MaterialesRueda.Num() == 0)
	{
		return;
	}
	bRuedasOcultas = !bVisibles;
	const int32 NumLods = GetMesh()->GetNumLODs();
	for (int32 Lod = 0; Lod < NumLods; ++Lod)
	{
		for (int32 M : MaterialesRueda)
		{
			GetMesh()->ShowMaterialSection(M, M, bVisibles, Lod);
		}
	}
}

void ACocheF1::TerminarCambioNeumaticos()
{
	bAnimCambio = false;
	for (USceneComponent* P : PivotesCambio)
	{
		if (P)
		{
			P->SetVisibility(false, true);
		}
	}
	SetRuedasVisibles(true);
}

// ---------------------------------------------------------------- Herramientas de editor

FString UHerramientasF1::PrepararFisicaVehiculo(UPhysicsAsset* Fisica, FName HuesoRaiz, FVector Centro, FVector Medidas)
{
	if (!Fisica)
	{
		return TEXT("sin asset de fisica");
	}
	Fisica->Modify();

	USkeletalBodySetup* Raiz = nullptr;
	int32 Quitados = 0;
	for (int32 i = Fisica->SkeletalBodySetups.Num() - 1; i >= 0; --i)
	{
		USkeletalBodySetup* B = Fisica->SkeletalBodySetups[i];
		if (B && B->BoneName == HuesoRaiz && !Raiz)
		{
			Raiz = B;
			continue;
		}
		Fisica->SkeletalBodySetups.RemoveAt(i);
		++Quitados;
	}
	Fisica->ConstraintSetup.Empty();

	if (!Raiz)
	{
		Raiz = NewObject<USkeletalBodySetup>(Fisica, NAME_None, RF_Transactional);
		Raiz->BoneName = HuesoRaiz;
		Fisica->SkeletalBodySetups.Add(Raiz);
	}
	Raiz->Modify();
	Raiz->RemoveSimpleCollision();
	// Centro y Medidas vienen en el espacio de la malla (cm). El hueso raiz del FBX de Blender lleva
	// escala x100 (y puede llevar giro): la caja va en el espacio del hueso, hay que deshacerlo o la
	// colision sale 100 veces mas grande y flotando sobre el coche
	FTransform Hueso = FTransform::Identity;
#if WITH_EDITOR
	if (USkeletalMesh* Malla = Fisica->GetPreviewMesh())
	{
		const FReferenceSkeleton& Ref = Malla->GetRefSkeleton();
		for (int32 i = Ref.FindBoneIndex(HuesoRaiz); i != INDEX_NONE; i = Ref.GetParentIndex(i))
		{
			Hueso = Hueso * Ref.GetRefBonePose()[i];
		}
	}
#endif
	const FVector Escala = Hueso.GetScale3D().GetAbs();
	const FVector EjeX = Hueso.InverseTransformVectorNoScale(FVector::XAxisVector);
	const FVector EjeY = Hueso.InverseTransformVectorNoScale(FVector::YAxisVector);
	FKBoxElem Caja(Medidas.X / Escala.X, Medidas.Y / Escala.Y, Medidas.Z / Escala.Z);
	Caja.Center = Hueso.InverseTransformPosition(Centro);
	Caja.Rotation = FRotationMatrix::MakeFromXY(EjeX, EjeY).Rotator();
	Raiz->AggGeom.BoxElems.Add(Caja);
	Raiz->PhysicsType = EPhysicsType::PhysType_Default;
	Raiz->CollisionTraceFlag = ECollisionTraceFlag::CTF_UseSimpleAsComplex;
	Raiz->InvalidatePhysicsData();
	Raiz->CreatePhysicsMeshes();

	Fisica->UpdateBodySetupIndexMap();
	Fisica->UpdateBoundsBodiesArray();
	Fisica->MarkPackageDirty();
	return FString::Printf(TEXT("cuerpo %s con caja %s en %s (hueso: escala %s giro %s); quitados %d cuerpos"), *HuesoRaiz.ToString(), *Medidas.ToString(),
		*Centro.ToString(), *Hueso.GetScale3D().ToString(), *Hueso.Rotator().ToString(), Quitados);
}

// ---------------------------------------------------------------- spray de agua (lluvia)

void ACocheF1::CrearSpray(const FVector& RuedaTrasera, float Suelo)
{
	if (!MaterialSpray || !MallaPlano || PlanosSpray.Num() > 0)
	{
		return;
	}
	RuedaSpray = RuedaTrasera;
	SueloSpray = Suelo;
	// version discreta: solo una estela baja y tenue detras de cada rueda trasera (sin cortinas)
	for (int32 k = 0; k < 2; ++k)
	{
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(this);
		P->SetStaticMesh(MallaPlano);
		UMaterialInstanceDynamic* M = UMaterialInstanceDynamic::Create(MaterialSpray, this);
		M->SetScalarParameterValue(TEXT("Opacidad"), 0.f);
		M->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.88f, 0.9f, 0.95f));
		P->SetMaterial(0, M);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCastShadow(false);
		P->SetupAttachment(GetMesh());
		P->SetVisibility(false);
		P->RegisterComponent();
		PlanosSpray.Add(P);
		MatsSpray.Add(M);
	}
}

void ACocheF1::ActualizarSpray(float DeltaSeconds)
{
	if (PlanosSpray.Num() == 0)
	{
		return;
	}
	// cuanto mas rapido, mas agua: aparece desde 50 km/h y es plena hacia 250
	const float Meta = FMath::SmoothStep(50.f, 250.f, GetVelocidadKmh());
	NivelSpray = FMath::FInterpTo(NivelSpray, Meta, DeltaSeconds, 2.5f);
	const float S = NivelSpray;
	const bool bVer = S > 0.02f;
	const float Velocidad = 0.6f + 2.2f * S;
	for (int32 k = 0; k < PlanosSpray.Num(); ++k)
	{
		UStaticMeshComponent* P = PlanosSpray[k];
		P->SetVisibility(bVer);
		if (!bVer)
		{
			continue;
		}
		// estela de cada rueda: lamina vertical baja que sale hacia atras
		const float Largo = 180.f + 420.f * S;
		const float Alto = 25.f + 45.f * S;
		const float Lado = k == 0 ? -RuedaSpray.Y : RuedaSpray.Y;
		P->SetRelativeLocation(FVector(RuedaSpray.X - Largo * 0.5f, Lado * (1.f + 0.1f * S), SueloSpray + Alto * 0.45f));
		P->SetRelativeRotation(FRotator(0.f, 0.f, 90.f));
		// escala X negativa: el principio de la malla (U = 0) queda pegado a la rueda
		P->SetRelativeScale3D(FVector(-Largo / 100.f, Alto / 100.f, 1.f));
		const float Opacidad = 0.35f * S;
		MatsSpray[k]->SetScalarParameterValue(TEXT("Opacidad"), Opacidad);
		MatsSpray[k]->SetScalarParameterValue(TEXT("Velocidad"), Velocidad + 0.13f * k);
	}
}


UGiroRuedasF1::UGiroRuedasF1()
{
	PrimaryComponentTick.bCanEverTick = true;
	// despues de mover los coches y evaluar su animacion; antes de pintar
	PrimaryComponentTick.TickGroup = TG_PostUpdateWork;
}

void UGiroRuedasF1::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (ACocheF1* Coche = Cast<ACocheF1>(GetOwner()))
	{
		Coche->ColocarRuedasPack(DeltaTime);
	}
}

void ACocheF1::ColocarRuedasPack(float DeltaTime)
{
	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov || PivotesRuedaPack.Num() != HuesosRuedaPack.Num())
	{
		return;
	}
	// los rivales que no salen en pantalla no necesitan colocar sus ruedas (ahorra unos ms con 17 coches)
	if (bEsBot && !GetMesh()->WasRecentlyRendered(0.25f))
	{
		return;
	}
	// giro maximo que se ve por fotograma: con pocos grados el ojo sigue la llanta y el desenfoque es suave
	constexpr float MaxGradosFotograma = 14.f;
	const TArray<FTransform>& Huesos = GetMesh()->GetComponentSpaceTransforms();
	for (int32 r = 0; r < PivotesRuedaPack.Num(); ++r)
	{
		USceneComponent* P = PivotesRuedaPack[r];
		const int32 Indice = GetMesh()->GetBoneIndex(HuesosRuedaPack[r]);
		if (!P || !Huesos.IsValidIndex(Indice) || !Mov->Wheels.IsValidIndex(r) || !Mov->Wheels[r])
		{
			continue;
		}
		const UChaosVehicleWheel* Rueda = Mov->Wheels[r];
		const float Paso = Rueda->GetRotationAngularVelocity() * DeltaTime;
		GiroVisual[r] = FMath::UnwindDegrees(GiroVisual[r] + FMath::Clamp(Paso, -MaxGradosFotograma, MaxGradosFotograma));
		P->SetRelativeLocationAndRotation(Huesos[Indice].GetLocation(), FRotator(GiroVisual[r], Rueda->GetSteerAngle(), 0.f));
	}
}
