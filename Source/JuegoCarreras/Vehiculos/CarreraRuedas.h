#pragma once

#include "CoreMinimal.h"
#include "ChaosVehicleWheel.h"
#include "CarreraRuedas.generated.h"

/** Rueda delantera: gira con la direccion, no recibe motor. */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaDelantera : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UCarreraRuedaDelantera();
};

/** Rueda trasera: traccion y freno de mano. */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaTrasera : public UChaosVehicleWheel
{
	GENERATED_BODY()

public:
	UCarreraRuedaTrasera();
};

/** Rueda delantera del todoterreno (traccion total, suspension larga). */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaTodoterrenoDelantera : public UCarreraRuedaDelantera
{
	GENERATED_BODY()

public:
	UCarreraRuedaTodoterrenoDelantera();
};

/** Rueda trasera del todoterreno. */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaTodoterrenoTrasera : public UCarreraRuedaTrasera
{
	GENERATED_BODY()

public:
	UCarreraRuedaTodoterrenoTrasera();
};
