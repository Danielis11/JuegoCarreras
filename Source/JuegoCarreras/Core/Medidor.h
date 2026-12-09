#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformTime.h"

/** Cronometros baratos para -MedirFPS: suman el tiempo de cada sistema del hilo de juego (en Shipping no hay stats). */
namespace Medidor
{
	enum EParte : int32 { GameMode, Bots, Coches, CochesF1, Hud, Minimapa, Ciclo, Num };
	inline double Acumulado[Num] = {};
	inline const TCHAR* Nombres[Num] = { TEXT("gamemode"), TEXT("bots"), TEXT("coche"), TEXT("f1"), TEXT("hud"), TEXT("minimapa"), TEXT("ciclo") };

	struct FTramo
	{
		EParte Parte;
		double Inicio;
		explicit FTramo(EParte P) : Parte(P), Inicio(FPlatformTime::Seconds()) {}
		~FTramo() { Acumulado[Parte] += FPlatformTime::Seconds() - Inicio; }
	};
}
