#pragma once

#include "CoreMinimal.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "CocheTodoterreno.generated.h"

class UStaticMeshComponent;

/** Todoterreno 4x4: mas lento, mas agarre y suspension larga. Usa los assets de /Game/Vehicles/OffroadCar. */
UCLASS()
class JUEGOCARRERAS_API ACocheTodoterreno : public ACarreraVehiculo
{
	GENERATED_BODY()

public:
	ACocheTodoterreno();

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Malla")
	TObjectPtr<UStaticMeshComponent> Carroceria;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Malla")
	TArray<TObjectPtr<UStaticMeshComponent>> Llantas;
};
