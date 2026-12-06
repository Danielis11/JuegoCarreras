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

/**
 * Vive durante toda la partida: guarda el catalogo y lo que el jugador elige en el menu.
 */
UCLASS()
class JUEGOCARRERAS_API UCarreraGameInstance : public UGameInstance
{
	GENERATED_BODY()

public:
	UCarreraGameInstance();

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
	int32 Bots = 5;

	static constexpr int32 MaxBots = 9;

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
};
