#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CocheF1.h"

#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Materials/MaterialInterface.h"

UCarreraGameInstance::UCarreraGameInstance()
{
	auto AgregarCoche = [this](const TCHAR* Nombre, TSubclassOf<ACarreraVehiculo> Clase, const TCHAR* Pintura,
		float Potencia, float Vel, float Acel, float Manejo)
	{
		FInfoCoche C;
		C.Nombre = FText::FromString(Nombre);
		C.Clase = Clase;
		if (Pintura)
		{
			C.Pintura = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(Pintura));
		}
		C.MultiplicadorPotencia = Potencia;
		C.Velocidad = Vel;
		C.Aceleracion = Acel;
		C.Manejo = Manejo;
		Coches.Add(C);
	};

	// Monoplazas de F1 (modelos de Sketchfab, CC-BY: ver README)
	AgregarCoche(TEXT("F1 Audi R26"), ACocheF1Audi::StaticClass(), nullptr, 1.00f, 1.00f, 0.98f, 0.95f);
	AgregarCoche(TEXT("F1 Red Bull RB22"), ACocheF1RB22::StaticClass(), nullptr, 1.03f, 1.00f, 1.00f, 0.92f);
	AgregarCoche(TEXT("F1 Concept"), ACocheF1Concept::StaticClass(), nullptr, 0.97f, 0.97f, 0.95f, 1.00f);
	AgregarCoche(TEXT("F1 Ferrari SF-26"), ACocheF1Ferrari::StaticClass(), nullptr, 1.02f, 1.01f, 0.99f, 0.94f);
	AgregarCoche(TEXT("F1 Mercedes W17"), ACocheF1W17::StaticClass(), nullptr, 1.01f, 1.02f, 1.00f, 0.93f);
	AgregarCoche(TEXT("F1 Aston Martin AMR23"), ACocheF1AMR23::StaticClass(), nullptr, 0.99f, 0.99f, 1.01f, 0.96f);
	AgregarCoche(TEXT("F1 Generico"), ACocheF1Generico::StaticClass(), nullptr, 0.98f, 0.98f, 0.97f, 0.98f);

	auto AgregarPista = [this](const TCHAR* Nombre, const TCHAR* Descripcion, const TCHAR* Mapa)
	{
		FInfoPista P;
		P.Nombre = FText::FromString(Nombre);
		P.Descripcion = FText::FromString(Descripcion);
		P.Mapa = Mapa;
		Pistas.Add(P);
	};

	// El juego es solo de F1: un circuito, el de Catalunya (modelo importado con Scripts/convertir_catalunya.py)
	AgregarPista(TEXT("Circuit de Barcelona-Catalunya"),
		TEXT("4,7 km y 16 curvas: recta de 1 km, la rapida curva 3, la chicane final y carril de boxes junto a los garajes."),
		TEXT("/Game/JuegoCarreras/Mapas/Circuito_Catalunya"));
}

FInfoCoche UCarreraGameInstance::GetCocheActual() const
{
	return Coches.IsValidIndex(CocheSeleccionado) ? Coches[CocheSeleccionado] : FInfoCoche();
}

FInfoCoche UCarreraGameInstance::GetCocheJugador(int32 Jugador) const
{
	const int32 I = Jugador == 0 ? CocheSeleccionado : CocheJugador2;
	return Coches.IsValidIndex(I) ? Coches[I] : GetCocheActual();
}

int32 UCarreraGameInstance::GetNumeroJugadores() const
{
	int32 N = bVieneDelMenu ? Jugadores : 1;
	FParse::Value(FCommandLine::Get(), TEXT("Jugadores="), N);
	return FMath::Clamp(N, 1, 2);
}

int32 UCarreraGameInstance::GetNumeroBots() const
{
	int32 N = bVieneDelMenu ? Bots : 5;
	FParse::Value(FCommandLine::Get(), TEXT("Bots="), N);
	return FMath::Clamp(N, 0, MaxBots);
}

FInfoPista UCarreraGameInstance::GetPistaActual() const
{
	return Pistas.IsValidIndex(PistaSeleccionada) ? Pistas[PistaSeleccionada] : FInfoPista();
}

float UCarreraGameInstance::GetHoraInicial() const
{
	switch (Hora)
	{
	case EHoraDelDia::Amanecer:      return 6.6f;
	case EHoraDelDia::Mediodia:      return 13.f;
	case EHoraDelDia::Atardecer:     return 18.2f;
	case EHoraDelDia::Noche:         return 22.5f;
	case EHoraDelDia::CicloCompleto: return 16.5f;
	}
	return 13.f;
}

FText UCarreraGameInstance::NombreHora(EHoraDelDia InHora)
{
	switch (InHora)
	{
	case EHoraDelDia::Amanecer:      return FText::FromString(TEXT("Amanecer"));
	case EHoraDelDia::Mediodia:      return FText::FromString(TEXT("Mediodía"));
	case EHoraDelDia::Atardecer:     return FText::FromString(TEXT("Atardecer"));
	case EHoraDelDia::Noche:         return FText::FromString(TEXT("Noche"));
	case EHoraDelDia::CicloCompleto: return FText::FromString(TEXT("Ciclo día/noche"));
	}
	return FText::GetEmpty();
}

void UCarreraGameInstance::EmpezarCarrera()
{
	if (!Pistas.IsValidIndex(PistaSeleccionada))
	{
		return;
	}
	bVieneDelMenu = true;
	UGameplayStatics::OpenLevel(this, FName(*Pistas[PistaSeleccionada].Mapa));
}

void UCarreraGameInstance::ReiniciarCarrera()
{
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
}

void UCarreraGameInstance::IrAlMenu()
{
	UGameplayStatics::OpenLevel(this, FName(*MapaMenu));
}
