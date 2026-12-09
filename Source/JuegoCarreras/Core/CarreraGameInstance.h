#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "CarreraGameInstance.generated.h"

class ACarreraVehiculo;
class UMaterialInterface;

UENUM(BlueprintType)
enum class EHoraDelDia : uint8
{
	Amanecer,
	Mediodia,
	Atardecer,
	Noche,
	CicloCompleto
};

/** Un coche del catalogo del menu. */
USTRUCT(BlueprintType)
struct FInfoCoche
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche")
	FText Nombre;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche")
	TSubclassOf<ACarreraVehiculo> Clase;

	/** Pintura opcional para la carroceria. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche")
	TSoftObjectPtr<UMaterialInterface> Pintura;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche", meta = (ClampMin = "0.5", ClampMax = "2"))
	float MultiplicadorPotencia = 1.f;

	// Barras del menu (0-1)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche", meta = (ClampMin = "0", ClampMax = "1"))
	float Velocidad = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche", meta = (ClampMin = "0", ClampMax = "1"))
	float Aceleracion = 0.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Coche", meta = (ClampMin = "0", ClampMax = "1"))
	float Manejo = 0.8f;
};

/** Una pista del catalogo del menu. */
USTRUCT(BlueprintType)
struct FInfoPista
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	FText Nombre;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	FText Descripcion;

	/** Ruta del mapa, p. ej. /Game/JuegoCarreras/Mapas/Circuito_Bosque */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	FString Mapa;
};

/** Un piloto del campeonato (el 0 es el jugador): se mantiene igual de ronda en ronda. */
USTRUCT(BlueprintType)
struct FPilotoCampeonato
{
	GENERATED_BODY()
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") FString Nombre;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") int32 Dorsal = 0;
	/** Indice en Coches (la carroceria / equipo). */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") int32 Coche = 0;
	/** -1 (el mas lento del nivel) a 1 (el mas rapido): fijo durante todo el campeonato. */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") float Talento = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") int32 Puntos = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") int32 Victorias = 0;
	/** Puesto en la ultima carrera (0 = sin correr) y tiempo de la ultima clasificacion. */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") int32 UltimoPuesto = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") float TiempoClasificacion = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato") bool bJugador = false;
};

/**
 * Vive durante toda la partida: guarda el catalogo y lo que el jugador elige en el menu.
 */
UCLASS()
class JUEGOCARRERAS_API UCarreraGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UCarreraGameInstance();
	virtual void Init() override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogo")
	TArray<FInfoCoche> Coches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogo")
	TArray<FInfoPista> Pistas;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Catalogo")
	FString MapaMenu = TEXT("/Game/JuegoCarreras/Mapas/MenuPrincipal");

	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 CocheSeleccionado = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 PistaSeleccionada = 0;

	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 Vueltas = 3;

	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	EHoraDelDia Hora = EHoraDelDia::Mediodia;

	/** Carrera con lluvia: pista mojada, menos agarre, spray y gotas. En campeonato lo decide cada ronda. */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	bool bLluvia = false;

	/** true si en el mundo de Ctx llueve (pruebas: -Lluvia). */
	static bool HayLluvia(const UObject* Ctx);

	/** true si la carrera se lanzo desde el menu (si no, cada mapa usa sus propios ajustes). */
	UPROPERTY(BlueprintReadOnly, Category = "Seleccion")
	bool bVieneDelMenu = false;

	/** 1 = un jugador; 2 = pantalla dividida (J1 teclado WASD, J2 flechas o mando). */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 Jugadores = 1;

	/** Coche del jugador 2 (indice en Coches). */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 CocheJugador2 = 1;

	/** Monoplazas controlados por la IA que salen en la parrilla. */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 Bots = 13;

	/** Como en la F1, dos coches por equipo: la parrilla llena es 2 x carrocerias (7 -> 14), contando a los jugadores. */
	int32 GetMaxBots() const { return FMath::Max(0, 2 * Coches.Num() - GetNumeroJugadores()); }

	/** Nivel de los rivales: 0 novato, 1 amateur, 2 profesional, 3 leyenda. */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 DificultadIA = 1;

	static constexpr int32 NumDificultades = 4;

	/** Dificultad de esta carrera: la del menu, o -Dificultad=N (pruebas). */
	int32 GetDificultadIA() const;
	static FText NombreDificultad(int32 Nivel);

	/** Caja de cambios elegida en el menu (true = manual con levas). */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	bool bCambioManual = true;

	/** Vista con la que empieza la carrera (ver ACarreraVehiculo::NombreModoCamara). */
	UPROPERTY(BlueprintReadWrite, Category = "Seleccion")
	int32 CamaraInicial = 0;

	/** Bots de esta carrera: los del menu, o -Bots=N en la linea de comandos (pruebas). */
	UFUNCTION(BlueprintPure, Category = "Seleccion")
	int32 GetNumeroBots() const;

	UFUNCTION(BlueprintPure, Category = "Seleccion")
	FInfoCoche GetCocheActual() const;

	/** Coche del jugador indicado (0 = J1, 1 = J2). */
	UFUNCTION(BlueprintPure, Category = "Seleccion")
	FInfoCoche GetCocheJugador(int32 Jugador) const;

	/** Jugadores de esta carrera: los del menu, o -Jugadores=2 en la linea de comandos (pruebas). */
	UFUNCTION(BlueprintPure, Category = "Seleccion")
	int32 GetNumeroJugadores() const;

	UFUNCTION(BlueprintPure, Category = "Seleccion")
	FInfoPista GetPistaActual() const;

	UFUNCTION(BlueprintPure, Category = "Seleccion")
	float GetHoraInicial() const;

	UFUNCTION(BlueprintPure, Category = "Seleccion")
	bool EsCicloCompleto() const { return Hora == EHoraDelDia::CicloCompleto; }

	UFUNCTION(BlueprintCallable, Category = "Flujo")
	void EmpezarCarrera();

	UFUNCTION(BlueprintCallable, Category = "Flujo")
	void ReiniciarCarrera();

	UFUNCTION(BlueprintCallable, Category = "Flujo")
	void IrAlMenu();

	static FText NombreHora(EHoraDelDia InHora);

	// ------------------------------------------------------------------ Campeonato
	/** Modo elegido en el menu: carrera rapida o campeonato de varias rondas. */
	UPROPERTY(BlueprintReadWrite, Category = "Campeonato")
	bool bModoCampeonato = false;
	UPROPERTY(BlueprintReadWrite, Category = "Campeonato")
	int32 NumRondas = 5;
	/** Antes de cada carrera, una clasificacion (vuelta de salida + vuelta lanzada) que decide la parrilla. */
	UPROPERTY(BlueprintReadWrite, Category = "Campeonato")
	bool bConClasificacion = true;

	/** Campeonato en curso (se pone al salir a pista desde el menu en modo campeonato). */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato")
	bool bCampeonatoActivo = false;
	/** Ronda que se esta disputando (1..NumRondas); NumRondas + 1 = terminado. */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato")
	int32 Ronda = 0;
	/** true mientras el mapa cargado es la sesion de clasificacion de la ronda. */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato")
	bool bSesionClasificacion = false;
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato")
	TArray<FPilotoCampeonato> Pilotos;
	/** Orden de salida de la carrera de esta ronda (indices en Pilotos). */
	UPROPERTY(BlueprintReadOnly, Category = "Campeonato")
	TArray<int32> Parrilla;
	/** true cuando la carrera de la ronda ya sumo puntos (para no sumarlos dos veces). */
	bool bRondaPuntuada = false;

	/** Puntos de la F1 por puesto (1.o 25, 2.o 18 ... 10.o 1). */
	static int32 PuntosPorPuesto(int32 Puesto);
	/** Ritmo medio de vuelta lanzada (s) de un bot con esa habilidad; calibrado en Catalunya. */
	static float VueltaReferencia(float Habilidad);
	static constexpr float VueltaBase = 104.2f;     // vuelta lanzada de un bot con habilidad 1.0 (s), medida en Catalunya
	static constexpr float ExponenteRitmo = 0.8f;   // 0.99 -> 105 s, 0.80 -> 125 s, 0.70 -> 138 s
	/** Habilidad de un piloto del campeonato segun la dificultad elegida y su talento. */
	float HabilidadPiloto(int32 Indice) const;

	UFUNCTION(BlueprintCallable, Category = "Campeonato")
	void EmpezarCampeonato();
	/** Crea los pilotos del campeonato (jugador + bots, dos por carroceria) y deja la ronda 1 lista. */
	void CrearPilotos();
	/** Carga la siguiente sesion: la clasificacion (si esta activada) o la carrera de la ronda. */
	void CargarSesion(bool bClasificacion);
	/** El jugador acabo la clasificacion: tiempos simulados de los bots y parrilla por tiempos. */
	void TerminarClasificacion(float TiempoJugador);
	/** La carrera de la ronda termino con este orden (indices en Pilotos): reparte puntos. */
	void RegistrarCarrera(const TArray<int32>& Orden);
	/** Boton "siguiente" de la pantalla final: carrera tras la clasificacion, o la ronda siguiente. */
	UFUNCTION(BlueprintCallable, Category = "Campeonato")
	void ContinuarCampeonato();
	bool CampeonatoTerminado() const { return bCampeonatoActivo && Ronda > NumRondas; }
	/** Indices de Pilotos ordenados por puntos (desempate: victorias, mejor ultimo puesto). */
	TArray<int32> ClasificacionGeneral() const;
	/** Hora del dia de cada ronda (van alternando: dia, atardecer, noche, amanecer). */
	EHoraDelDia HoraDeRonda(int32 R) const;
	/** Si llueve en la ronda R (al azar, ~1 de cada 3, fijo para todo el campeonato). */
	bool LluviaDeRonda(int32 R) const;
	int32 SemillaClima = 0;
};
