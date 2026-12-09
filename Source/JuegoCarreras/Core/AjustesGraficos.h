#pragma once

#include "CoreMinimal.h"

/** Ajustes graficos del juego (sobre UGameUserSettings): se aplican al momento y se guardan en GameUserSettings.ini. */
namespace AjustesGraficos
{
	/** Calidad general 0..3 (baja, media, alta, epica) o -1 si los ajustes sueltos no coinciden con ninguna. */
	int32 GetCalidad();
	void SetCalidad(int32 Nivel);

	/** Ajustes sueltos 0..3: 0 sombras, 1 iluminacion (GI y reflejos), 2 efectos y postproceso, 3 texturas, 4 distancia de vision, 5 vegetacion, 6 antialiasing. */
	constexpr int32 NumGrupos = 7;
	int32 GetGrupo(int32 Grupo);
	void SetGrupo(int32 Grupo, int32 Nivel);

	/** Resolucion interna en % (50..100). */
	int32 GetResolucion();
	void SetResolucion(int32 Porcentaje);

	/** Limite de FPS (0 = sin limite). */
	int32 GetLimiteFPS();
	void SetLimiteFPS(int32 Fps);

	bool GetVSync();
	void SetVSync(bool b);

	/** 0 pantalla completa, 1 ventana sin bordes, 2 ventana. */
	int32 GetModoPantalla();
	void SetModoPantalla(int32 Modo);

	/** Contador de FPS en el HUD. */
	bool GetMostrarFPS();
	void SetMostrarFPS(bool b);

	/** Mide CPU y GPU y elige la calidad para este equipo. */
	void Detectar();
	/** La primera vez que se abre el juego (sin medicion guardada) detecta la calidad sola. */
	void PrimeraVez();

	/** "GPU · CPU · nucleos · RAM" para ensenarlo en el menu. */
	FString DescribirEquipo();
	/** Resultado de la ultima deteccion ("" si no se ha hecho). */
	FString DescribirDeteccion();

	FText NombreNivel(int32 Nivel);
}
