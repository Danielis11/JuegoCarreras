#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Controller.h"
#include "ControladorBot.generated.h"

class ACarreraVehiculo;
class ACarreraGameMode;

/**
 * Piloto de la IA para un F1. Sigue la linea central del circuito (ACarreraGameMode::GetTrazado)
 * con "pure pursuit", va a la velocidad que el GameMode calcula para cada punto (curvas y frenadas),
 * esquiva al coche de delante para adelantar y, con los neumaticos gastados o pinchados,
 * entra por el carril de boxes, para en el box y vuelve a la pista.
 * Lo crea ACarreraGameMode::CrearBots.
 */
UCLASS()
class JUEGOCARRERAS_API AControladorBot : public AController
{
	GENERATED_BODY()

public:
	AControladorBot();

	virtual void Tick(float DeltaSeconds) override;

	/** Fraccion de la velocidad maxima en curva que se atreve a llevar (0.85 - 1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	float Habilidad = 0.95f;

	/** Separacion lateral preferida respecto a la linea central (cm, + = derecha). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	float Desvio = 0.f;

	/** Desgaste a partir del cual decide parar en boxes. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bot")
	float DesgasteParaParar = 0.7f;

private:
	enum class EFaseBoxes : uint8 { EnPista, PorCarril };

	/** Punto a Distancia cm por delante del indice I en la linea P (cerrada o abierta). */
	static FVector PuntoAdelante(const TArray<FVector>& P, int32 I, float Distancia, bool bCerrada, int32* OutIndice = nullptr);

	void Conducir(ACarreraVehiculo* Coche, const FVector& Objetivo, float VelocidadObjetivo, float DeltaSeconds);
	float EvitarTrafico(ACarreraVehiculo* Coche, float VelocidadObjetivo, float DeltaSeconds);
	float EvitarTraficoAntiguo(ACarreraVehiculo* Coche, float VelObjetivo, float DeltaSeconds);
	/** Estrategia: ¿parar en esta vuelta? Devuelve el compuesto a montar (0-4) o -1 si sigue. */
	int32 DecidirParada(class ACocheF1* F1, class ACarreraGameMode* GM);

	int32 Indice = -1;
	int32 IndiceCarril = 0;
	EFaseBoxes Fase = EFaseBoxes::EnPista;
	bool bParadaHecha = false;
	int32 ParadasAlEntrar = 0;
	float DesvioEvasion = 0.f;
	float TiempoEnredado = 0.f;
	float TiempoAtascado = 0.f;
	float TiempoFuera = 0.f;
	FVector PosicionBox = FVector::ZeroVector;
	FVector DireccionBox = FVector::ForwardVector;
	bool bHayBox = false;
	float ProximoLogBox = 0.f;
	int32 VueltaEntradaBoxes = -1;

	// estrategia de neumaticos
	bool bEstrategiaLista = false;
	float UmbralDesgaste = 0.8f;      // cuanto desgaste tolera este piloto antes de parar
	bool bPrefiereFullWet = false;
	int32 VueltaMedida = -1;
	int32 ParadasMedida = 0;
	float DesgasteInicioVuelta = 0.f;
	float DesgastePorVuelta = 0.f;

	// adelantamientos
	float SignoCurva = 0.f;           // +1 curva hacia la derecha delante, -1 izquierda, 0 recta
	float LadoAdelanto = 0.f;
	float TiempoLado = 0.f;
};
