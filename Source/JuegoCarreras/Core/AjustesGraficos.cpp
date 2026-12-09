#include "Core/AjustesGraficos.h"
#include "GameFramework/GameUserSettings.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformMemory.h"
#include "RHI.h"

namespace
{
	UGameUserSettings* Ajustes() { return GEngine ? GEngine->GetGameUserSettings() : nullptr; }

	void Guardar()
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->ApplySettings(false);
			A->SaveSettings();
		}
	}
	const TCHAR* SeccionGraficos = TEXT("/Script/JuegoCarreras.Graficos");
}

namespace AjustesGraficos
{
	int32 GetCalidad()
	{
		UGameUserSettings* A = Ajustes();
		return A ? A->GetOverallScalabilityLevel() : 3;
	}

	void SetCalidad(int32 Nivel)
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->SetOverallScalabilityLevel(FMath::Clamp(Nivel, 0, 3));
			Guardar();
		}
	}

	int32 GetGrupo(int32 Grupo)
	{
		UGameUserSettings* A = Ajustes();
		if (!A) { return 3; }
		switch (Grupo)
		{
		case 0: return A->GetShadowQuality();
		case 1: return A->GetGlobalIlluminationQuality();
		case 2: return A->GetVisualEffectQuality();
		case 3: return A->GetTextureQuality();
		case 4: return A->GetViewDistanceQuality();
		case 5: return A->GetFoliageQuality();
		default: return A->GetAntiAliasingQuality();
		}
	}

	void SetGrupo(int32 Grupo, int32 Nivel)
	{
		UGameUserSettings* A = Ajustes();
		if (!A) { return; }
		Nivel = FMath::Clamp(Nivel, 0, 3);
		switch (Grupo)
		{
		case 0: A->SetShadowQuality(Nivel); A->SetShadingQuality(Nivel); break;
		case 1: A->SetGlobalIlluminationQuality(Nivel); A->SetReflectionQuality(Nivel); break;
		case 2: A->SetVisualEffectQuality(Nivel); A->SetPostProcessingQuality(Nivel); break;
		case 3: A->SetTextureQuality(Nivel); break;
		case 4: A->SetViewDistanceQuality(Nivel); break;
		case 5: A->SetFoliageQuality(Nivel); break;
		default: A->SetAntiAliasingQuality(Nivel); break;
		}
		Guardar();
	}

	int32 GetResolucion()
	{
		UGameUserSettings* A = Ajustes();
		if (!A) { return 100; }
		float Normalizado = 1.f, Actual = 100.f, Min = 0.f, Max = 100.f;
		A->GetResolutionScaleInformationEx(Normalizado, Actual, Min, Max);
		return FMath::RoundToInt(Actual);
	}

	void SetResolucion(int32 Porcentaje)
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->SetResolutionScaleValueEx(static_cast<float>(FMath::Clamp(Porcentaje, 50, 100)));
			Guardar();
		}
	}

	int32 GetLimiteFPS()
	{
		UGameUserSettings* A = Ajustes();
		return A ? FMath::RoundToInt(A->GetFrameRateLimit()) : 0;
	}

	void SetLimiteFPS(int32 Fps)
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->SetFrameRateLimit(static_cast<float>(FMath::Max(Fps, 0)));
			Guardar();
		}
	}

	bool GetVSync()
	{
		UGameUserSettings* A = Ajustes();
		return A && A->IsVSyncEnabled();
	}

	void SetVSync(bool b)
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->SetVSyncEnabled(b);
			Guardar();
		}
	}

	int32 GetModoPantalla()
	{
		UGameUserSettings* A = Ajustes();
		return A ? static_cast<int32>(A->GetFullscreenMode()) : 2;
	}

	void SetModoPantalla(int32 Modo)
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->SetFullscreenMode(static_cast<EWindowMode::Type>(FMath::Clamp(Modo, 0, 2)));
			if (Modo != 2)
			{
				A->SetScreenResolution(A->GetDesktopResolution());
			}
			Guardar();
		}
	}

	bool GetMostrarFPS()
	{
		bool b = false;
		GConfig->GetBool(SeccionGraficos, TEXT("MostrarFPS"), b, GGameUserSettingsIni);
		return b;
	}

	void SetMostrarFPS(bool b)
	{
		GConfig->SetBool(SeccionGraficos, TEXT("MostrarFPS"), b, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}

	void Detectar()
	{
		if (UGameUserSettings* A = Ajustes())
		{
			A->RunHardwareBenchmark();
			A->ApplyHardwareBenchmarkResults();
			A->SaveSettings();
		}
	}

	void PrimeraVez()
	{
		UGameUserSettings* A = Ajustes();
		if (A && A->GetLastCPUBenchmarkResult() < 0.f)
		{
			Detectar();
		}
	}

	FString DescribirEquipo()
	{
		const uint64 GB = FPlatformMemory::GetConstants().TotalPhysical / (1024ull * 1024ull * 1024ull);
		return FString::Printf(TEXT("%s\n%s\n%d núcleos  ·  %llu GB de RAM"), *GRHIAdapterName.TrimStartAndEnd(),
			*FPlatformMisc::GetCPUBrand().TrimStartAndEnd(), FPlatformMisc::NumberOfCoresIncludingHyperthreads(), GB + 1);
	}

	FString DescribirDeteccion()
	{
		UGameUserSettings* A = Ajustes();
		if (!A || A->GetLastCPUBenchmarkResult() < 0.f)
		{
			return FString();
		}
		return FString::Printf(TEXT("Puntuación del equipo: CPU %.0f  ·  GPU %.0f  (100 = equipo medio)"), A->GetLastCPUBenchmarkResult(), A->GetLastGPUBenchmarkResult());
	}

	FText NombreNivel(int32 Nivel)
	{
		static const TCHAR* Nombres[4] = { TEXT("BAJA"), TEXT("MEDIA"), TEXT("ALTA"), TEXT("ÉPICA") };
		return FText::FromString(Nivel >= 0 && Nivel < 4 ? Nombres[Nivel] : TEXT("PERSONALIZADA"));
	}
}
