#include "Core/CarreraGameInstance.h"
#include "Core/AjustesGraficos.h"
#include "Core/AjustesJuego.h"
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
	AgregarCoche(TEXT("F1 Ferrari SF-26"), ACocheF1Ferrari::StaticClass(), nullptr, 1.02f, 1.01f, 0.99f, 0.94f);
	AgregarCoche(TEXT("F1 Mercedes W17"), ACocheF1W17::StaticClass(), nullptr, 1.01f, 1.02f, 1.00f, 0.93f);
	AgregarCoche(TEXT("F1 Aston Martin AMR23"), ACocheF1AMR23::StaticClass(), nullptr, 0.99f, 0.99f, 1.01f, 0.96f);
	AgregarCoche(TEXT("F1 Cadillac MAC-26"), ACocheF1Cadillac::StaticClass(), nullptr, 1.00f, 0.99f, 0.99f, 0.96f);
	AgregarCoche(TEXT("F1 Alpine A525"), ACocheF1Alpine::StaticClass(), nullptr, 0.99f, 1.00f, 1.00f, 0.95f);
	AgregarCoche(TEXT("F1 McLaren Gulf"), ACocheF1McLaren::StaticClass(), nullptr, 1.02f, 1.01f, 1.00f, 0.94f);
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
	AgregarPista(TEXT("Autodromo Nazionale Monza"),
		TEXT("5,8 km, el templo de la velocidad: rectas larguisimas, las chicanes, Lesmo y la Parabolica."),
		TEXT("/Game/JuegoCarreras/Mapas/Circuito_Monza"));
	AgregarPista(TEXT("Circuit de Spa-Francorchamps"),
		TEXT("7 km y 19 curvas entre bosques: Eau Rouge y Raidillon, la larga recta de Kemmel y la chicane de la parada de autobus."),
		TEXT("/Game/JuegoCarreras/Mapas/Circuito_Spa"));
	AgregarPista(TEXT("Sepang International Circuit"),
		TEXT("5,54 km con dos rectas paralelas unidas por la horquilla final, curvas rapidas y calor tropical."),
		TEXT("/Game/JuegoCarreras/Mapas/Circuito_Sepang"));
	AgregarPista(TEXT("Shanghai International Circuit"),
		TEXT("5,45 km: el caracol de las curvas 1 y 2, la recta trasera de 1,2 km y la horquilla final."),
		TEXT("/Game/JuegoCarreras/Mapas/Circuito_Shanghai"));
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
	if (bCampeonatoActivo)
	{
		// campeonato: en la clasificacion se sale solo; en la carrera, todos los pilotos del campeonato
		N = bSesionClasificacion ? 0 : FMath::Max(0, Pilotos.Num() - 1);
	}
	FParse::Value(FCommandLine::Get(), TEXT("Bots="), N);
	return FMath::Clamp(N, 0, GetMaxBots());
}

int32 UCarreraGameInstance::GetDificultadIA() const
{
	int32 N = DificultadIA;
	FParse::Value(FCommandLine::Get(), TEXT("Dificultad="), N);
	return FMath::Clamp(N, 0, NumDificultades - 1);
}

FText UCarreraGameInstance::NombreDificultad(int32 Nivel)
{
	static const TCHAR* Nombres[] = { TEXT("NOVATO"), TEXT("AMATEUR"), TEXT("PROFESIONAL"), TEXT("LEYENDA") };
	return FText::FromString(Nombres[FMath::Clamp(Nivel, 0, NumDificultades - 1)]);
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
	if (bCampeonatoActivo)
	{
		bLluvia = false;   // el clima lo decidia la ronda: en el menu vuelve a "seco"
	}
	bCampeonatoActivo = false;
	UGameplayStatics::OpenLevel(this, FName(*MapaMenu));
}

// ------------------------------------------------------------------ Campeonato

int32 UCarreraGameInstance::PuntosPorPuesto(int32 Puesto)
{
	static const int32 Tabla[] = { 25, 18, 15, 12, 10, 8, 6, 4, 2, 1 };
	return (Puesto >= 1 && Puesto <= 10) ? Tabla[Puesto - 1] : 0;
}

float UCarreraGameInstance::VueltaReferencia(float Habilidad)
{
	// medido con bots en Catalunya (Scripts: -Dificultad=0 y 3, vuelta lanzada): el tiempo crece al bajar la habilidad
	return VueltaBase / FMath::Max(0.5f, FMath::Pow(Habilidad, ExponenteRitmo));
}

float UCarreraGameInstance::HabilidadPiloto(int32 Indice) const
{
	static const float Base[] = { 0.80f, 0.90f, 0.96f, 1.00f };
	static const float Margen[] = { 0.05f, 0.04f, 0.025f, 0.015f };
	const int32 Nivel = GetDificultadIA();
	const float T = Pilotos.IsValidIndex(Indice) ? Pilotos[Indice].Talento : 0.f;
	return FMath::Clamp(Base[Nivel] + Margen[Nivel] * (T - 0.5f), 0.70f, 1.02f);
}

EHoraDelDia UCarreraGameInstance::HoraDeRonda(int32 R) const
{
	static const EHoraDelDia Orden[] = { EHoraDelDia::Mediodia, EHoraDelDia::Atardecer, EHoraDelDia::Noche, EHoraDelDia::Amanecer };
	return Orden[FMath::Max(0, R - 1) % UE_ARRAY_COUNT(Orden)];
}

void UCarreraGameInstance::Init()
{
	Super::Init();
	// primera vez que se abre el juego: calidad grafica segun el equipo (luego se cambia en AJUSTES > GRAFICOS)
	if (!GIsEditor && !FParse::Param(FCommandLine::Get(), TEXT("SinDeteccion")))
	{
		AjustesGraficos::PrimeraVez();
	}
	AjustesJuego::AplicarGlobales(this);   // volumen general, daltonismo y desenfoque guardados
	// Pruebas: -CampeonatoPrueba=Q arranca en la clasificacion de la ronda 1; =C en su carrera (parrilla al azar)
	FString Modo;
	if (FParse::Value(FCommandLine::Get(), TEXT("CampeonatoPrueba="), Modo))
	{
		CrearPilotos();
		bVieneDelMenu = true;
		bSesionClasificacion = Modo.StartsWith(TEXT("Q"));
		if (!bSesionClasificacion)
		{
			for (int32 i = 0; i < Pilotos.Num(); ++i) { Parrilla.Add(i); }
			for (int32 i = Parrilla.Num() - 1; i > 0; --i) { Parrilla.Swap(i, FMath::RandRange(0, i)); }
		}
	}
}

bool UCarreraGameInstance::LluviaDeRonda(int32 R) const
{
	FRandomStream Azar(SemillaClima * 7919 + R * 104729);
	return Azar.FRand() < 0.34f;
}

bool UCarreraGameInstance::HayLluvia(const UObject* Ctx)
{
	static const bool bForzada = FParse::Param(FCommandLine::Get(), TEXT("Lluvia"));
	if (bForzada)
	{
		return true;
	}
	const UWorld* W = Ctx ? Ctx->GetWorld() : nullptr;
	const UCarreraGameInstance* GI = W ? Cast<UCarreraGameInstance>(W->GetGameInstance()) : nullptr;
	return GI && GI->bLluvia;
}

void UCarreraGameInstance::EmpezarCampeonato()
{
	SemillaClima = FMath::Rand();
	CrearPilotos();
	CargarSesion(bConClasificacion);
}

void UCarreraGameInstance::CrearPilotos()
{
	// parrilla llena: dos pilotos por carroceria; el jugador ocupa uno de los asientos de su equipo
	static const TCHAR* Nombres[] = { TEXT("VAL"), TEXT("NOR"), TEXT("MRC"), TEXT("OKA"), TEXT("DUV"), TEXT("HRT"), TEXT("ARJ"), TEXT("KOW"), TEXT("FER"),
		TEXT("BRA"), TEXT("SIL"), TEXT("TAK"), TEXT("LUN"), TEXT("ROV"), TEXT("ZEP"), TEXT("QUI"), TEXT("ELM"), TEXT("PAX"), TEXT("IBR"), TEXT("GOM"), TEXT("YAN") };
	static const int32 Dorsales[] = { 8, 12, 19, 21, 29, 36, 47, 58, 72, 3, 6, 10, 15, 24, 33, 41, 52, 66, 77, 84, 91 };
	Jugadores = 1;
	Pilotos.Reset();
	FPilotoCampeonato Yo;
	Yo.Nombre = TEXT("T\u00DA");
	Yo.Dorsal = 9;
	Yo.Coche = CocheSeleccionado;
	Yo.bJugador = true;
	Pilotos.Add(Yo);
	TArray<int32> Asientos;
	for (int32 v = 0; v < 2; ++v)
	{
		for (int32 c = 0; c < Coches.Num(); ++c)
		{
			Asientos.Add(c);
		}
	}
	Asientos.RemoveSingle(CocheSeleccionado);
	const int32 NumBots = FMath::Min(Asientos.Num(), (int32)UE_ARRAY_COUNT(Nombres));
	for (int32 b = 0; b < NumBots; ++b)
	{
		FPilotoCampeonato P;
		P.Nombre = Nombres[b];
		P.Dorsal = Dorsales[b];
		P.Coche = Asientos[b];
		// talento repartido de forma pareja (y algo de azar) para que haya de todo en la parrilla
		P.Talento = FMath::Clamp(1.f - (float)b / FMath::Max(1, NumBots - 1) + FMath::FRandRange(-0.12f, 0.12f), 0.f, 1.f);
		Pilotos.Add(P);
	}
	Bots = NumBots;
	bCampeonatoActivo = true;
	Ronda = 1;
	bRondaPuntuada = false;
	Parrilla.Reset();
}

void UCarreraGameInstance::CargarSesion(bool bClasificacion)
{
	bSesionClasificacion = bClasificacion;
	Hora = HoraDeRonda(Ronda);
	bLluvia = LluviaDeRonda(Ronda);
	if (!bClasificacion && Parrilla.Num() != Pilotos.Num())
	{
		// sin clasificacion: la primera ronda sale en orden aleatorio y las demas segun el campeonato
		Parrilla.Reset();
		if (Ronda <= 1)
		{
			for (int32 i = 0; i < Pilotos.Num(); ++i) { Parrilla.Add(i); }
			for (int32 i = Parrilla.Num() - 1; i > 0; --i) { Parrilla.Swap(i, FMath::RandRange(0, i)); }
		}
		else
		{
			Parrilla = ClasificacionGeneral();
		}
	}
	bRondaPuntuada = false;
	EmpezarCarrera();
}

void UCarreraGameInstance::TerminarClasificacion(float TiempoJugador)
{
	for (int32 i = 0; i < Pilotos.Num(); ++i)
	{
		FPilotoCampeonato& P = Pilotos[i];
		if (P.bJugador)
		{
			P.TiempoClasificacion = TiempoJugador > 0.f ? TiempoJugador : 999.f;
		}
		else
		{
			// el ritmo del bot en una vuelta lanzada, con un poco de variacion (unos sacan la vuelta y otros no)
			P.TiempoClasificacion = VueltaReferencia(HabilidadPiloto(i)) * (1.f + FMath::FRandRange(-0.006f, 0.010f));
		}
	}
	Parrilla.Reset();
	for (int32 i = 0; i < Pilotos.Num(); ++i) { Parrilla.Add(i); }
	Parrilla.Sort([this](int32 A, int32 B) { return Pilotos[A].TiempoClasificacion < Pilotos[B].TiempoClasificacion; });
}

void UCarreraGameInstance::RegistrarCarrera(const TArray<int32>& Orden)
{
	if (bRondaPuntuada)
	{
		return;
	}
	bRondaPuntuada = true;
	for (FPilotoCampeonato& P : Pilotos)
	{
		P.UltimoPuesto = 0;
	}
	for (int32 k = 0; k < Orden.Num(); ++k)
	{
		if (Pilotos.IsValidIndex(Orden[k]))
		{
			FPilotoCampeonato& P = Pilotos[Orden[k]];
			P.UltimoPuesto = k + 1;
			P.Puntos += PuntosPorPuesto(k + 1);
			P.Victorias += k == 0 ? 1 : 0;
		}
	}
}

void UCarreraGameInstance::ContinuarCampeonato()
{
	if (!bCampeonatoActivo)
	{
		ReiniciarCarrera();
		return;
	}
	if (bSesionClasificacion)
	{
		CargarSesion(false);       // de la clasificacion a la carrera de la misma ronda
		return;
	}
	if (bRondaPuntuada)
	{
		++Ronda;
	}
	if (CampeonatoTerminado())
	{
		bCampeonatoActivo = false;
		IrAlMenu();
		return;
	}
	Parrilla.Reset();
	CargarSesion(bConClasificacion);
}

TArray<int32> UCarreraGameInstance::ClasificacionGeneral() const
{
	TArray<int32> Orden;
	for (int32 i = 0; i < Pilotos.Num(); ++i) { Orden.Add(i); }
	Orden.Sort([this](int32 A, int32 B)
	{
		const FPilotoCampeonato& PA = Pilotos[A];
		const FPilotoCampeonato& PB = Pilotos[B];
		if (PA.Puntos != PB.Puntos) { return PA.Puntos > PB.Puntos; }
		if (PA.Victorias != PB.Victorias) { return PA.Victorias > PB.Victorias; }
		const int32 UA = PA.UltimoPuesto > 0 ? PA.UltimoPuesto : 99;
		const int32 UB = PB.UltimoPuesto > 0 ? PB.UltimoPuesto : 99;
		return UA < UB;
	});
	return Orden;
}
