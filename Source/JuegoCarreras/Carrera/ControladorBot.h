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

	int32 Indice = -1;
	int32 IndiceCarril = 0;
	EFaseBoxes Fase = EFaseBoxes::EnPista;
	bool bParadaHecha = false;
	int32 ParadasAlEntrar = 0;
	float DesvioEvasion = 0.f;
	float TiempoAtascado = 0.f;
	float TiempoFuera = 0.f;
	FVector PosicionBox = FVector::ZeroVector;
	bool bHayBox = false;
};
