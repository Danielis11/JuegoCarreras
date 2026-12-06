#include "Vehiculos/CocheVariedad.h"

#include "Animation/AnimInstance.h"
#include "ChaosVehicleWheel.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/SpringArmComponent.h"
#include "UObject/ConstructorHelpers.h"

void ACocheVariedad::Configurar(const FConfigVariedad& C)
{
	ConstructorHelpers::FObjectFinder<USkeletalMesh> Malla(C.Malla);
	if (Malla.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(Malla.Object);
	}
	ConstructorHelpers::FClassFinder<UAnimInstance> Anim(C.Anim);
	if (Anim.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(Anim.Class);
	}
	ConstructorHelpers::FClassFinder<UChaosVehicleWheel> Delantera(C.RuedaDelantera);
	ConstructorHelpers::FClassFinder<UChaosVehicleWheel> Trasera(C.RuedaTrasera);

	// Las ruedas del pack no siempre traen el eje ni la traccion bien puestos (el Camper y el Camion
	// vienen sin ruedas motrices): se fijan aqui, solo en memoria, segun el tipo de traccion.
	if (Delantera.Succeeded())
	{
		UChaosVehicleWheel* R = Delantera.Class->GetDefaultObject<UChaosVehicleWheel>();
		R->AxleType = EAxleType::Front;
		R->bAffectedBySteering = true;
		R->bAffectedByEngine = true; // con el eje definido, la traccion la decide el diferencial del coche
		R->bAffectedByHandbrake = false;
	}
	if (Trasera.Succeeded())
	{
		UChaosVehicleWheel* R = Trasera.Class->GetDefaultObject<UChaosVehicleWheel>();
		R->AxleType = EAxleType::Rear;
		R->bAffectedBySteering = false;
		R->bAffectedByEngine = true;
		R->bAffectedByHandbrake = true;
	}

	UChaosWheeledVehicleMovementComponent* Mov = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	const TCHAR* Huesos[4] = { TEXT("Wheel_Front_Left"), TEXT("Wheel_Front_Right"), TEXT("Wheel_Rear_Left"), TEXT("Wheel_Rear_Right") };
	Mov->WheelSetups.SetNum(4);
	for (int32 i = 0; i < 4; ++i)
	{
		Mov->WheelSetups[i].BoneName = FName(Huesos[i]);
		Mov->WheelSetups[i].WheelClass = i < 2 ? Delantera.Class : Trasera.Class;
		Mov->WheelSetups[i].AdditionalOffset = FVector::ZeroVector;
	}

	Mov->Mass = C.Masa;
	Mov->ChassisHeight = 140.f;
	Mov->EngineSetup.MaxTorque = C.Par;
	Mov->EngineSetup.MaxRPM = C.RPM;
	Mov->EngineSetup.EngineIdleRPM = 1000.f;
	Mov->DifferentialSetup.DifferentialType = C.Traccion;
	Mov->DifferentialSetup.FrontRearSplit = 0.5f;
	Mov->bEnableCenterOfMassOverride = C.bCentroMasa;
	Mov->CenterOfMassOverride = C.CentroMasa;
	Mov->SteeringSetup.SteeringType = ESteeringType::AngleRatio;
	Mov->SteeringSetup.AngleRatio = 0.7f;
	ConfigurarDireccionSegunVelocidad(Mov);

	BrazoCamara->TargetArmLength = C.DistanciaCamara;
	BrazoCamara->SetRelativeLocation(BrazoCamara->GetRelativeLocation() + FVector(0.f, 0.f, C.AlturaCamara));

	FaroIzquierdo->SetRelativeLocation(FVector(C.Faro.X, -C.Faro.Y, C.Faro.Z));
	FaroDerecho->SetRelativeLocation(FVector(C.Faro.X, C.Faro.Y, C.Faro.Z));

	FrenoRuedas = C.FrenoMaximo;
	RadioRueda = C.RadioRueda;

	// La pintura del juego taparia las texturas del pack (luces, rejillas...): se dejan los colores originales
	IndiceMaterialCarroceria = INDEX_NONE;
}

void ACocheVariedad::BeginPlay()
{
	Super::BeginPlay();

	UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	if (!Mov)
	{
		return;
	}
	const EVehicleDifferential Dif = Mov->DifferentialSetup.DifferentialType;
	for (int32 i = 0; i < Mov->Wheels.Num(); ++i)
	{
		const UChaosVehicleWheel* Rueda = Mov->Wheels[i];
		if (!Rueda)
		{
			continue;
		}
		const bool bMotriz = Dif == EVehicleDifferential::AllWheelDrive
			|| (Dif == EVehicleDifferential::FrontWheelDrive && Rueda->AxleType == EAxleType::Front)
			|| (Dif == EVehicleDifferential::RearWheelDrive && Rueda->AxleType == EAxleType::Rear);
		if (RadioRueda > 0.f)
		{
			Mov->SetWheelRadius(i, RadioRueda);
		}
		Mov->SetWheelFrictionMultiplier(i, AgarreRuedas);
		Mov->SetWheelMaxBrakeTorque(i, FrenoRuedas);
		Mov->SetABSEnabled(i, true);
		Mov->SetTractionControlEnabled(i, bMotriz);
		if (Rueda->bAffectedBySteering)
		{
			Mov->SetWheelMaxSteerAngle(i, GiroMaximoRuedas);
		}
	}
}

#define RUTA_VV TEXT("/Game/VehicleVarietyVol2/")

ACocheSedan::ACocheSedan()
{
	FConfigVariedad C;
	C.Malla = RUTA_VV TEXT("Skeletons/SK_Sedan_01a.SK_Sedan_01a");
	C.Anim = RUTA_VV TEXT("Blueprints/Sedan/Sedan_Config/ABP_Sedan_Chaos");
	C.RuedaDelantera = RUTA_VV TEXT("Blueprints/Sedan/Sedan_Config/BP_Sedan_FrontWheel_Chaos");
	C.RuedaTrasera = RUTA_VV TEXT("Blueprints/Sedan/Sedan_Config/BP_Sedan_RearWheel_Chaos");
	C.Masa = 1500.f;
	C.Par = 480.f;
	C.Traccion = EVehicleDifferential::FrontWheelDrive;
	C.CentroMasa = FVector(10.f, 0.f, 40.f);
	C.bCentroMasa = true;
	C.Faro = FVector(225.f, 70.f, 70.f);
	Configurar(C);
}

ACocheSUV::ACocheSUV()
{
	FConfigVariedad C;
	C.Malla = RUTA_VV TEXT("Skeletons/SK_SUV_01a.SK_SUV_01a");
	C.Anim = RUTA_VV TEXT("Blueprints/SUV/SUV_Config/ABP_SUV_Chaos");
	C.RuedaDelantera = RUTA_VV TEXT("Blueprints/SUV/SUV_Config/BP_SUV_FrontWheel_Chaos");
	C.RuedaTrasera = RUTA_VV TEXT("Blueprints/SUV/SUV_Config/BP_SUV_RearWheel_Chaos");
	C.Masa = 2000.f;
	C.Par = 650.f;
	C.Traccion = EVehicleDifferential::AllWheelDrive;
	C.CentroMasa = FVector(20.f, 0.f, 55.f);
	C.bCentroMasa = true;
	C.DistanciaCamara = 720.f;
	C.AlturaCamara = 30.f;
	C.Faro = FVector(225.f, 80.f, 95.f);
	Configurar(C);
}

ACocheCamper::ACocheCamper()
{
	FConfigVariedad C;
	C.Malla = RUTA_VV TEXT("Skeletons/SK_CamperVan_01a.SK_CamperVan_01a");
	C.Anim = RUTA_VV TEXT("Blueprints/Campervan/Campervan_Config/ABP_Campervan_Chaos");
	C.RuedaDelantera = RUTA_VV TEXT("Blueprints/Campervan/Campervan_Config/BP_Campervan_FrontWheel_Chaos");
	C.RuedaTrasera = RUTA_VV TEXT("Blueprints/Campervan/Campervan_Config/BP_Campervan_RearWheel_Chaos");
	C.Masa = 3200.f;
	C.Par = 850.f;
	C.CentroMasa = FVector(60.f, 0.f, 70.f);
	C.bCentroMasa = true;
	C.DistanciaCamara = 950.f;
	C.AlturaCamara = 110.f;
	C.Faro = FVector(290.f, 90.f, 100.f);
	C.FrenoMaximo = 6000.f;
	Configurar(C);
}

ACocheCamion::ACocheCamion()
{
	FConfigVariedad C;
	C.Malla = RUTA_VV TEXT("Skeletons/SK_BoxTruck_01a.SK_BoxTruck_01a");
	C.Anim = RUTA_VV TEXT("Blueprints/BoxTruck/BoxTruck_VehicleConfig/ABP_BoxTruck_Chaos");
	C.RuedaDelantera = RUTA_VV TEXT("Blueprints/BoxTruck/BoxTruck_VehicleConfig/BP_BoxTruck_FrontWheel_Chaos");
	C.RuedaTrasera = RUTA_VV TEXT("Blueprints/BoxTruck/BoxTruck_VehicleConfig/BP_BoxTruck_RearWheel_Chaos");
	C.Masa = 3000.f;
	C.Par = 900.f;
	C.CentroMasa = FVector(40.f, 0.f, 70.f);
	C.bCentroMasa = true;
	C.DistanciaCamara = 950.f;
	C.AlturaCamara = 110.f;
	C.Faro = FVector(265.f, 95.f, 110.f);
	C.FrenoMaximo = 6000.f;
	Configurar(C);
}

#undef RUTA_VV

// Volumen 1: animacion de ruedas = copia de la del Sedan adaptada al esqueleto del vol. 1 (Scripts/preparar_vol1.py)
#define RUTA_V1 TEXT("/Game/VehicleVarietyPack/Skeletons/")
#define ANIM_V1 TEXT("/Game/JuegoCarreras/Vehiculos/ABP_Vol1_Chaos")
#define RUEDA_D TEXT("/Game/VehicleVarietyVol2/Blueprints/Sedan/Sedan_Config/BP_Sedan_FrontWheel_Chaos")
#define RUEDA_T TEXT("/Game/VehicleVarietyVol2/Blueprints/Sedan/Sedan_Config/BP_Sedan_RearWheel_Chaos")

ACocheHatchback::ACocheHatchback()
{
	FConfigVariedad C;
	C.Malla = RUTA_V1 TEXT("SK_Hatchback.SK_Hatchback");
	C.Anim = ANIM_V1; C.RuedaDelantera = RUEDA_D; C.RuedaTrasera = RUEDA_T;
	C.Masa = 1200.f;
	C.Par = 400.f;
	C.Traccion = EVehicleDifferential::FrontWheelDrive;
	C.CentroMasa = FVector(10.f, 0.f, 40.f);
	C.bCentroMasa = true;
	C.RadioRueda = 27.f;
	C.Faro = FVector(190.f, 60.f, 65.f);
	Configurar(C);
}

ACochePickup::ACochePickup()
{
	FConfigVariedad C;
	C.Malla = RUTA_V1 TEXT("SK_Pickup.SK_Pickup");
	C.Anim = ANIM_V1; C.RuedaDelantera = RUEDA_D; C.RuedaTrasera = RUEDA_T;
	C.Masa = 2100.f;
	C.Par = 700.f;
	C.CentroMasa = FVector(20.f, 0.f, 55.f);
	C.bCentroMasa = true;
	C.RadioRueda = 30.f;
	C.DistanciaCamara = 760.f;
	C.AlturaCamara = 40.f;
	C.Faro = FVector(260.f, 70.f, 90.f);
	Configurar(C);
}

ACocheDeportivoGT::ACocheDeportivoGT()
{
	FConfigVariedad C;
	C.Malla = RUTA_V1 TEXT("SK_SportsCar.SK_SportsCar");
	C.Anim = ANIM_V1; C.RuedaDelantera = RUEDA_D; C.RuedaTrasera = RUEDA_T;
	C.Masa = 1350.f;
	C.Par = 560.f;
	C.RPM = 6500.f;
	C.CentroMasa = FVector(0.f, 0.f, 30.f);
	C.bCentroMasa = true;
	C.RadioRueda = 32.f;
	C.Faro = FVector(230.f, 75.f, 60.f);
	Configurar(C);
}

ACocheSUVClasico::ACocheSUVClasico()
{
	FConfigVariedad C;
	C.Malla = RUTA_V1 TEXT("SK_SUV.SK_SUV");
	C.Anim = ANIM_V1; C.RuedaDelantera = RUEDA_D; C.RuedaTrasera = RUEDA_T;
	C.Masa = 2200.f;
	C.Par = 680.f;
	C.Traccion = EVehicleDifferential::AllWheelDrive;
	C.CentroMasa = FVector(20.f, 0.f, 60.f);
	C.bCentroMasa = true;
	C.RadioRueda = 38.f;
	C.DistanciaCamara = 760.f;
	C.AlturaCamara = 40.f;
	C.Faro = FVector(250.f, 80.f, 100.f);
	Configurar(C);
}

ACocheCamionGrande::ACocheCamionGrande()
{
	FConfigVariedad C;
	C.Malla = RUTA_V1 TEXT("SK_Truck_Box.SK_Truck_Box");
	C.Anim = ANIM_V1; C.RuedaDelantera = RUEDA_D; C.RuedaTrasera = RUEDA_T;
	C.Masa = 4000.f;
	C.Par = 1000.f;
	C.CentroMasa = FVector(40.f, 0.f, 80.f);
	C.bCentroMasa = true;
	C.RadioRueda = 43.f;
	C.DistanciaCamara = 1150.f;
	C.AlturaCamara = 150.f;
	C.Faro = FVector(330.f, 95.f, 120.f);
	C.FrenoMaximo = 7000.f;
	Configurar(C);
}

#undef RUTA_V1
#undef ANIM_V1
#undef RUEDA_D
#undef RUEDA_T
