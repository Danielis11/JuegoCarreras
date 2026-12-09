#include "Core/AjustesJuego.h"
#include "Misc/ConfigCacheIni.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "HAL/IConsoleManager.h"
#include "Blueprint/WidgetBlueprintLibrary.h"

namespace
{
	const TCHAR* SeccionAjustes = TEXT("/Script/JuegoCarreras.Ajustes");
	const TCHAR* ClavesAjustes[] = { TEXT("VolumenGeneral"), TEXT("VolumenMotor"), TEXT("VolumenEfectos"), TEXT("VolumenRadio"), TEXT("Vibracion"),
		TEXT("Sensibilidad"), TEXT("EscalaHUD"), TEXT("Daltonismo"), TEXT("Desenfoque"), TEXT("MovimientoCamara"), TEXT("AyudaFrenada") };
	const int32 DefectoAjustes[] = { 10, 10, 10, 10, 10, 10, 100, 0, 1, 1, 0 };
	const int32 MinimoAjustes[] = { 0, 0, 0, 0, 0, 5, 80, 0, 0, 0, 0 };
	const int32 MaximoAjustes[] = { 10, 10, 10, 10, 10, 15, 130, 3, 1, 1, 1 };
	constexpr int32 NumOpciones = static_cast<int32>(AjustesJuego::EOpcion::Num);
	static_assert(UE_ARRAY_COUNT(ClavesAjustes) == NumOpciones && UE_ARRAY_COUNT(DefectoAjustes) == NumOpciones, "faltan opciones");

	int32 ValoresAjustes[NumOpciones];
	bool bAjustesCargados = false;

	void CargarAjustes()
	{
		if (bAjustesCargados || !GConfig)
		{
			return;
		}
		bAjustesCargados = true;
		for (int32 i = 0; i < NumOpciones; ++i)
		{
			int32 V = DefectoAjustes[i];
			GConfig->GetInt(SeccionAjustes, ClavesAjustes[i], V, GGameUserSettingsIni);
			ValoresAjustes[i] = FMath::Clamp(V, MinimoAjustes[i], MaximoAjustes[i]);
		}
	}
}

namespace AjustesJuego
{
	int32 Get(EOpcion O)
	{
		CargarAjustes();
		return bAjustesCargados ? ValoresAjustes[static_cast<int32>(O)] : DefectoAjustes[static_cast<int32>(O)];
	}

	void Set(EOpcion O, int32 Valor)
	{
		CargarAjustes();
		const int32 i = static_cast<int32>(O);
		ValoresAjustes[i] = FMath::Clamp(Valor, MinimoAjustes[i], MaximoAjustes[i]);
		GConfig->SetInt(SeccionAjustes, ClavesAjustes[i], ValoresAjustes[i], GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	void Rango(EOpcion O, int32& Min, int32& Max)
	{
		Min = MinimoAjustes[static_cast<int32>(O)];
		Max = MaximoAjustes[static_cast<int32>(O)];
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
