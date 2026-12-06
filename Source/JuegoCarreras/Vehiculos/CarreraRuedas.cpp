#include "Vehiculos/CarreraRuedas.h"

UCarreraRuedaDelantera::UCarreraRuedaDelantera()
{
	AxleType = EAxleType::Front;
	WheelRadius = 39.f;
	WheelWidth = 35.f;
	bAffectedBySteering = true;
	MaxSteerAngle = 36.f;
	bAffectedByEngine = false;
	bAffectedByHandbrake = false;
	FrictionForceMultiplier = 3.5f;
	CorneringStiffness = 1400.f;
	MaxBrakeTorque = 4500.f;
	bABSEnabled = true;
}

UCarreraRuedaTrasera::UCarreraRuedaTrasera()
{
	AxleType = EAxleType::Rear;
	WheelRadius = 39.f;
	WheelWidth = 35.f;
	bAffectedBySteering = false;
	MaxSteerAngle = 0.f;
	bAffectedByEngine = true;
	bAffectedByHandbrake = true;
	MaxHandBrakeTorque = 6000.f;
	FrictionForceMultiplier = 3.5f;
	CorneringStiffness = 1400.f;
	MaxBrakeTorque = 4500.f;
	bABSEnabled = true;
	bTractionControlEnabled = true;
}

static void ConfigurarRuedaTodoterreno(UChaosVehicleWheel* Rueda)
{
	Rueda->WheelRadius = 50.f;
	Rueda->WheelWidth = 40.f;
	Rueda->CorneringStiffness = 750.f;
	Rueda->FrictionForceMultiplier = 4.f;
	Rueda->bAffectedByEngine = true;
	Rueda->SuspensionMaxRaise = 20.f;
	Rueda->SuspensionMaxDrop = 20.f;
	Rueda->WheelLoadRatio = 1.f;
	Rueda->SpringRate = 100.f;
	Rueda->SpringPreload = 100.f;
	Rueda->SweepShape = ESweepShape::Shapecast;
	Rueda->MaxBrakeTorque = 3000.f;
	Rueda->bABSEnabled = true;
	Rueda->bTractionControlEnabled = true;
	Rueda->MaxHandBrakeTorque = 6000.f;
}

UCarreraRuedaTodoterrenoDelantera::UCarreraRuedaTodoterrenoDelantera()
{
	ConfigurarRuedaTodoterreno(this);
}

UCarreraRuedaTodoterrenoTrasera::UCarreraRuedaTodoterrenoTrasera()
{
	ConfigurarRuedaTodoterreno(this);
}
