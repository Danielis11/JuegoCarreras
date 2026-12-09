#include "Core/AjustesJuego.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "HAL/IConsoleManager.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

namespace
{
	const TCHAR* Seccion = TEXT("/Script/JuegoCarreras.Ajustes");
	const TCHAR* Claves[] = { TEXT("VolumenGeneral"), TEXT("VolumenMotor"), TEXT("VolumenEfectos"), TEXT("VolumenRadio"), TEXT("Vibracion"),
		TEXT("Sensibilidad"), TEXT("EscalaHUD"), TEXT("Daltonismo"), TEXT("Desenfoque"), TEXT("MovimientoCamara"), TEXT("AyudaFrenada") };
	const int32 Defecto[] = { 10, 10, 10, 10, 10, 10, 100, 0, 1, 1, 0 };
	const int32 Minimo[] = { 0, 0, 0, 0, 0, 5, 80, 0, 0, 0, 0 };
	const int32 Maximo[] = { 10, 10, 10, 10, 10, 15, 130, 3, 1, 1, 1 };
	constexpr int32 N = static_cast<int32>(AjustesJuego::EOpcion::Num);
	static_assert(UE_ARRAY_COUNT(Claves) == N && UE_ARRAY_COUNT(Defecto) == N, "faltan opciones");

	int32 Valores[N];
	bool bCargado = false;

	void Cargar()
	{
		if (bCargado || !GConfig)
		{
			return;
		}
		bCargado = true;
		for (int32 i = 0; i < N; ++i)
		{
			int32 V = Defecto[i];
			GConfig->GetInt(Seccion, Claves[i], V, GGameUserSettingsIni);
			Valores[i] = FMath::Clamp(V, Minimo[i], Maximo[i]);
		}
	}
}

namespace AjustesJuego
{
	int32 Get(EOpcion O)
	{
		Cargar();
		return bCargado ? Valores[static_cast<int32>(O)] : Defecto[static_cast<int32>(O)];
	}

	void Set(EOpcion O, int32 Valor)
	{
		Cargar();
		const int32 i = static_cast<int32>(O);
		Valores[i] = FMath::Clamp(Valor, Minimo[i], Maximo[i]);
		GConfig->SetInt(Seccion, Claves[i], Valores[i], GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	void Rango(EOpcion O, int32& Min, int32& Max)
	{
		Min = Minimo[static_cast<int32>(O)];
		Max = Maximo[static_cast<int32>(O)];
	}

	float Volumen(EOpcion Canal)
	{
		return Get(Canal) / 10.f;
	}

	void AplicarGlobales(UObject* Contexto)
	{
		if (GEngine)
		{
			if (FAudioDeviceHandle Audio = GEngine->GetMainAudioDevice())
			{
				Audio->SetTransientPrimaryVolume(Volumen(EOpcion::VolumenGeneral));
			}
		}
		// correccion de color para daltonismo (la hace Slate en toda la imagen)
		const int32 D = Get(EOpcion::Daltonismo);
		static const EColorVisionDeficiency Tipos[] = { EColorVisionDeficiency::NormalVision, EColorVisionDeficiency::Protanope,
			EColorVisionDeficiency::Deuteranope, EColorVisionDeficiency::Tritanope };
		UWidgetBlueprintLibrary::SetColorVisionDeficiencyType(Tipos[FMath::Clamp(D, 0, 3)], 10.f, D > 0, false);
		// desenfoque de movimiento (con prioridad sobre la calidad grafica)
		if (IConsoleVariable* MB = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MotionBlurQuality")))
		{
			MB->Set(Get(EOpcion::Desenfoque) ? 4 : 0, ECVF_SetByGameSetting);
		}
	}
}
