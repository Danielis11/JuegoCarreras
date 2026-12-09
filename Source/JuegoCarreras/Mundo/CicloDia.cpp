#include "Mundo/CicloDia.h"
#include "Core/Medidor.h"
#include "Misc/CommandLine.h"
#include "Core/CarreraGameInstance.h"
#include "Pistas/CircuitoSpline.h"
#include "Pistas/LucesPista.h"

#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/PostProcessVolume.h"

ACicloDia::ACicloDia()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Raiz"));
}

ACicloDia* ACicloDia::Buscar(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ACicloDia> It(const_cast<UWorld*>(World)); It; ++It)
	{
		return *It;
	}
	return nullptr;
}

void ACicloDia::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	AplicarHora();
}

void ACicloDia::BeginPlay()
{
	Super::BeginPlay();

	if (bUsarSeleccionDelMenu)
	{
		if (const UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
		{
			if (GI->bVieneDelMenu)
			{
				Hora = GI->GetHoraInicial();
			}
		}
	}
	// El ciclo dia/noche siempre corre durante la partida: el menu solo elige la hora de salida
	// (-HoraSalida=19 en la linea de comandos para pruebas)
	FParse::Value(FCommandLine::Get(), TEXT("HoraSalida="), Hora);
	bCicloActivo = true;
	bLluvia = UCarreraGameInstance::HayLluvia(this);

	AplicarHora();
	ActualizarLuces(true);
}

void ACicloDia::Tick(float DeltaSeconds)
{
	Medidor::FTramo TramoMedidor(Medidor::Ciclo);
	Super::Tick(DeltaSeconds);

	if (bCicloActivo)
	{
		Hora += DeltaSeconds * 24.f / (DuracionDiaMinutos * 60.f);
		if (Hora >= 24.f)
		{
			Hora -= 24.f;
		}
		AplicarHora();
		ActualizarLuces(false);
	}
}

void ACicloDia::SetHora(float NuevaHora)
{
	Hora = FMath::Fmod(FMath::Max(0.f, NuevaHora), 24.f);
	AplicarHora();
	ActualizarLuces(false);
}

bool ACicloDia::EsDeNoche() const
{
	return Hora < 7.f || Hora > 17.4f;  // en cuanto el sol baja y empieza a oscurecer
}

void ACicloDia::AplicarHora()
{
	// Elevacion del sol: 6h = 0 (horizonte), 12h = 90 (arriba), 18h = 180 (horizonte opuesto)
	const float Elevacion = (Hora - 6.f) / 12.f * 180.f;
	const float SenoSol = FMath::Sin(FMath::DegreesToRadians(Elevacion));

	if (Sol)
	{
		Sol->SetActorRotation(FRotator(-Elevacion, OrientacionYaw, 0.f));
		if (ULightComponent* Luz = Sol->GetLightComponent())
		{
			Luz->SetIntensity(IntensidadSol * FMath::Clamp(SenoSol * 4.f, 0.f, 1.f) * (bLluvia ? 0.22f : 1.f));
			const FLinearColor Calido(1.f, 0.55f, 0.3f);
			const FLinearColor Color = FMath::Lerp(Calido, FLinearColor::White, FMath::Clamp(SenoSol * 2.f, 0.f, 1.f));
			Luz->SetLightColor(bLluvia ? FMath::Lerp(Color, FLinearColor(0.7f, 0.78f, 0.9f), 0.7f) : Color);
		}
	}

	if (Luna)
	{
		Luna->SetActorRotation(FRotator(-(Elevacion + 180.f), OrientacionYaw + 25.f, 0.f));
		if (ULightComponent* Luz = Luna->GetLightComponent())
		{
			Luz->SetIntensity(IntensidadLuna * FMath::Clamp(-SenoSol * 4.f, 0.f, 1.f));
			Luz->SetLightColor(FLinearColor(0.6f, 0.7f, 1.f));
		}
	}
}

void ACicloDia::ActualizarLuces(bool bForzar)
{
	// con lluvia los focos de la pista se encienden tambien de dia
	const bool bNoche = EsDeNoche() || bLluvia;
	if (!bForzar && bLucesIniciadas && bNoche == bNocheAnterior)
	{
		return;
	}
	bNocheAnterior = bNoche;
	bLucesIniciadas = true;

	for (TActorIterator<ACircuitoSpline> It(GetWorld()); It; ++It)
	{
		It->SetLucesEncendidas(bNoche);
	}
	for (TActorIterator<ALucesPista> It(GetWorld()); It; ++It)
	{
		It->SetEncendidas(bNoche);
	}
	// de noche (no con lluvia de dia) la camara no se aclara por debajo de ExposicionMinNoche
	const bool bOscuro = EsDeNoche();
	for (TActorIterator<APostProcessVolume> It(GetWorld()); It; ++It)
	{
		APostProcessVolume* V = *It;
		if (!V->bUnbound || !V->Settings.bOverride_AutoExposureMinBrightness)
		{
			continue;
		}
		const float* Dia = ExposicionMinDia.Find(V);
		const float MinDia = Dia ? *Dia : V->Settings.AutoExposureMinBrightness;
		if (!Dia)
		{
			ExposicionMinDia.Add(V, MinDia);
		}
		static const float MinNoche = [this] { float E = ExposicionMinNoche; FParse::Value(FCommandLine::Get(), TEXT("ExposicionNoche="), E); return E; }();
		V->Settings.AutoExposureMinBrightness = bOscuro ? FMath::Max(MinDia, MinNoche) : MinDia;
		V->Settings.bOverride_AutoExposureMaxBrightness = true;
		V->Settings.AutoExposureMaxBrightness = bOscuro ? FMath::Max(MinNoche, 2.f) : 20.f;
	}
}
