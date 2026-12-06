#include "Mundo/CicloDia.h"
#include "Misc/CommandLine.h"
#include "Core/CarreraGameInstance.h"
#include "Pistas/CircuitoSpline.h"
#include "Pistas/LucesPista.h"

#include "Components/LightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"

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

	AplicarHora();
	ActualizarLuces(true);
}

void ACicloDia::Tick(float DeltaSeconds)
{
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
			Luz->SetIntensity(IntensidadSol * FMath::Clamp(SenoSol * 4.f, 0.f, 1.f));
			const FLinearColor Calido(1.f, 0.55f, 0.3f);
			Luz->SetLightColor(FMath::Lerp(Calido, FLinearColor::White, FMath::Clamp(SenoSol * 2.f, 0.f, 1.f)));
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
	const bool bNoche = EsDeNoche();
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
}
