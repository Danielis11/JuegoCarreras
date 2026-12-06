#pragma once

#include "CoreMinimal.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "CocheDeportivo.generated.h"

/** Coche deportivo listo para jugar: usa SKM_SportsCar de /Game/Vehicles/SportsCar. */
UCLASS()
class JUEGOCARRERAS_API ACocheDeportivo : public ACarreraVehiculo
{
	GENERATED_BODY()

public:
	ACocheDeportivo();
};
