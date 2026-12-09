#pragma once

#include "CoreMinimal.h"

/**
 * Ajustes de sonido, controles y accesibilidad. Se guardan en GameUserSettings.ini y se leen de memoria
 * (se pueden consultar cada fotograma sin coste).
 */
namespace AjustesJuego
{
	enum class EOpcion : uint8
	{
		VolumenGeneral,     // 0..10
		VolumenMotor,       // 0..10
		VolumenEfectos,     // 0..10
		VolumenRadio,       // 0..10
		Vibracion,          // 0..10 (0 = apagada)
		Sensibilidad,       // 5..15 (10 = normal): direccion con mando
		EscalaHUD,          // 80..130 (%)
		Daltonismo,         // 0 no, 1 protanopia, 2 deuteranopia, 3 tritanopia
		Desenfoque,         // 0/1 desenfoque de movimiento
		MovimientoCamara,   // 0/1 el campo de vision se abre con la velocidad
		AyudaFrenada,       // 0/1 frena sola antes de las curvas
		Num
	};

	int32 Get(EOpcion O);
	void Set(EOpcion O, int32 Valor);
	/** Valor min y max de cada opcion. */
	void Rango(EOpcion O, int32& Min, int32& Max);

	/** Volumen de un canal 0..1 (ya multiplicado por el general no: el general va en el dispositivo de audio). */
	float Volumen(EOpcion Canal);

	/** Aplica lo que es global (volumen general, daltonismo, desenfoque). Llamar al arrancar y al cambiar. */
	void AplicarGlobales(UObject* Contexto);
}
