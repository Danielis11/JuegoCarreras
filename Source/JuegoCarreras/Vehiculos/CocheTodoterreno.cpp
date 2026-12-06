#include "Vehiculos/CocheTodoterreno.h"
#include "Vehiculos/CarreraRuedas.h"

#include "Animation/AnimInstance.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

ACocheTodoterreno::ACocheTodoterreno()
{
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Malla(TEXT("/Game/Vehicles/OffroadCar/SKM_Offroad.SKM_Offroad"));
	if (Malla.Succeeded())
	{
		GetMesh()->SetSkeletalMesh(Malla.Object);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> Anim(TEXT("/Game/Vehicles/OffroadCar/Offroad_AnimBP"));
	if (Anim.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(Anim.Class);
	}

	static ConstructorHelpers::FObjectFinder<UStaticMesh> MallaCarroceria(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Body.SM_Offroad_Body"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> MallaLlanta(TEXT("/Game/Vehicles/OffroadCar/SM_Offroad_Tire.SM_Offroad_Tire"));

	Carroceria = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Carroceria"));
	Carroceria->SetupAttachment(GetMesh());
	Carroceria->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (MallaCarroceria.Succeeded())
	{
		Carroceria->SetStaticMesh(MallaCarroceria.Object);
	}

	const TCHAR* Sockets[4] = { TEXT("VisWheel_FL"), TEXT("VisWheel_FR"), TEXT("VisWheel_BL"), TEXT("VisWheel_BR") };
	for (int32 i = 0; i < 4; ++i)
	{
		UStaticMeshComponent* Llanta = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Llanta%d"), i));
		Llanta->SetupAttachment(GetMesh(), FName(Sockets[i]));
		Llanta->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		if (MallaLlanta.Succeeded())
		{
			Llanta->SetStaticMesh(MallaLlanta.Object);
		}
		Llantas.Add(Llanta);
	}

	UChaosWheeledVehicleMovementComponent* Mov = CastChecked<UChaosWheeledVehicleMovementComponent>(GetVehicleMovement());
	Mov->ChassisHeight = 160.f;
	Mov->DragCoefficient = 0.1f;
	Mov->DownforceCoefficient = 0.1f;
	Mov->CenterOfMassOverride = FVector(0.f, 0.f, 75.f);
	Mov->bEnableCenterOfMassOverride = true;

	Mov->WheelSetups[0].WheelClass = UCarreraRuedaTodoterrenoDelantera::StaticClass();
	Mov->WheelSetups[0].BoneName = FName("PhysWheel_FL");
	Mov->WheelSetups[1].WheelClass = UCarreraRuedaTodoterrenoDelantera::StaticClass();
	Mov->WheelSetups[1].BoneName = FName("PhysWheel_FR");
	Mov->WheelSetups[2].WheelClass = UCarreraRuedaTodoterrenoTrasera::StaticClass();
	Mov->WheelSetups[2].BoneName = FName("PhysWheel_BL");
	Mov->WheelSetups[3].WheelClass = UCarreraRuedaTodoterrenoTrasera::StaticClass();
	Mov->WheelSetups[3].BoneName = FName("PhysWheel_BR");

	Mov->EngineSetup.MaxTorque = 600.f;
	Mov->EngineSetup.MaxRPM = 5000.f;
	Mov->EngineSetup.EngineIdleRPM = 1200.f;
	Mov->EngineSetup.EngineBrakeEffect = 0.05f;

	Mov->DifferentialSetup.DifferentialType = EVehicleDifferential::AllWheelDrive;
	Mov->DifferentialSetup.FrontRearSplit = 0.5f;
	Mov->SteeringSetup.SteeringType = ESteeringType::AngleRatio;
	Mov->SteeringSetup.AngleRatio = 0.7f;
	ConfigurarDireccionSegunVelocidad(Mov);

	// faros mas altos
	FaroIzquierdo->SetRelativeLocation(FVector(210.f, -75.f, 120.f));
	FaroDerecho->SetRelativeLocation(FVector(210.f, 75.f, 120.f));
	IndiceMaterialCarroceria = INDEX_NONE;
}
