#include "Vehiculos/CocheF1.h"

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
#include "Misc/CommandLine.h"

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
	Mov->TransmissionSetup.bUseAutoReverse = true;
	Mov->TransmissionSetup.FinalRatio = 4.2f;
	Mov->TransmissionSetup.ForwardGearRatios = { 3.2f, 2.6f, 2.18f, 1.88f, 1.67f, 1.5f, 1.37f, 1.26f };
	Mov->TransmissionSetup.ReverseGearRatios = { 3.6f };
	Mov->TransmissionSetup.ChangeUpRPM = 12200.f;
	Mov->TransmissionSetup.ChangeDownRPM = 8000.f;
	Mov->TransmissionSetup.GearChangeTime = 0.05f;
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
	BrazoCamara->CameraLagSpeed = 12.f;
	BrazoCamara->CameraRotationLagSpeed = 9.f;
	Camara->FieldOfView = 100.f;
	IntensidadFaros = 4000.f;  // un F1 casi no lleva faros: la pista la iluminan las torres (ALucesPista)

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
	MaterialLuz = MatLuz.Succeeded() ? MatLuz.Object : (MatBasico.Succeeded() ? MatBasico.Object : nullptr);
	MallaLuz = Cubo.Succeeded() ? Cubo.Object : nullptr;
	MaterialBasico = MatBasico.Succeeded() ? MatBasico.Object : nullptr;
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

// ---------------------------------------------------------------- DRS, neumaticos y boxes

namespace
{
	// Agarre relativo y desgaste (fraccion por km) de cada compuesto
	constexpr float AgarreCompuesto[3] = { 1.10f, 1.00f, 0.93f };
	constexpr float DesgastePorKm[3] = { 0.12f, 0.075f, 0.045f };
}

FText ACocheF1::NombreNeumatico(ENeumaticoF1 N)
{
	switch (N)
	{
	case ENeumaticoF1::Blando: return FText::FromString(TEXT("BLANDO"));
	case ENeumaticoF1::Duro:   return FText::FromString(TEXT("DURO"));
	default:                   return FText::FromString(TEXT("MEDIO"));
	}
}

FLinearColor ACocheF1::ColorNeumatico(ENeumaticoF1 N)
{
	switch (N)
	{
	case ENeumaticoF1::Blando: return FLinearColor(0.95f, 0.08f, 0.08f);
	case ENeumaticoF1::Duro:   return FLinearColor(0.92f, 0.92f, 0.92f);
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
		ColorEquipo = Colores[Indice];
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
	}
	AplicarAerodinamica();
	AplicarAgarre();
	CrearLuces();
	OnActorHit.AddDynamic(this, &ACocheF1::AlChocarF1);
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
	const bool bParpadeo = bLimitadorBoxes && FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.5f) < 0.25f;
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

void ACocheF1::AlChocarF1(AActor* Propio, AActor* Otro, FVector Impulso, const FHitResult& Hit)
{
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
	float F = AgarreCompuesto[(int32)Neumatico] * (1.f - 0.3f * FMath::Pow(Desgaste, 1.6f));
	if (Desgaste >= 1.f)
	{
		F *= 0.85f; // neumatico destrozado: "acantilado" de agarre
	}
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
	const float Trasera = AgarreTraseroExtra * (1.f - 0.16f * Nervio);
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
	Camara->FieldOfView = bDRSAbierto ? 104.f : 100.f;
}

void ACocheF1::AlternarDRS()
{
	if (bDRSAbierto)
	{
		bDRSAbierto = false;
	}
	else if (bPuedeConducir && !bEnParada && GetVelocidadKmh() >= VelocidadMinimaDRS)
	{
		bDRSAbierto = true;
	}
	AplicarAerodinamica();
}

void ACocheF1::ElegirNeumatico(int32 Tipo)
{
	const ENeumaticoF1 N = (ENeumaticoF1)FMath::Clamp(Tipo, 0, 2);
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

void ACocheF1::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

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
		Desgaste = FMath::Min(1.f, Desgaste + Km * DesgastePorKm[(int32)Neumatico] * Factor * Multiplicador);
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

	// Parada en boxes: detenerse dentro de la zona marcada
	// Prueba: -PruebaParada hace una parada (con su animacion) a los 7 s, sin tener que llegar a boxes
	static const bool bPruebaParada = FParse::Param(FCommandLine::Get(), TEXT("PruebaParada"));
	const bool bForzarParada = bPruebaParada && !bEsBot && NumeroParadas == 0 && W->GetTimeSeconds() > 7.f && Kmh < 8.f;
	if (!bEnParada && (bForzarParada || (bEnZonaBoxes && bPuedeConducir && !bCarreraTerminada && VueltaActual > 0 && Kmh < 8.f)))
	{
		bEnParada = true;
		FinParada = W->GetTimeSeconds() + DuracionParada;
		SetPuedeConducir(false);
		EmpezarCambioNeumaticos();
		bDRSAbierto = false;
		AplicarAerodinamica();
	}
	if (bEnParada)
	{
		ActualizarCambioNeumaticos();
	}
	if (bEnParada && W->GetTimeSeconds() >= FinParada)
	{
		bEnParada = false;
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

void ACocheF1::SetRuedasVisibles(bool bVisibles)
{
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
