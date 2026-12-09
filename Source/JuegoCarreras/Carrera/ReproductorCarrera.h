#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ReproductorCarrera.generated.h"

class ACarreraVehiculo;
class ACameraActor;

/** Una muestra de la grabacion: donde estaba el coche y a que velocidad. */
struct FMuestraRepeticion
{
	float T = 0.f;
	FVector Pos = FVector::ZeroVector;
	FQuat Rot = FQuat::Identity;
	float Kmh = 0.f;
};

/**
 * Repeticion de la carrera con camaras de television.
 *  - Graba la posicion de todos los coches (20 por segundo, ultimos 100 s).
 *  - Al terminar, Empezar() congela la fisica y reproduce el final de la carrera siguiendo a un coche con
 *    un "realizador" que alterna camaras de pista (con zoom de tele), helicoptero, camara a bordo y lateral.
 */
UCLASS()
class JUEGOCARRERAS_API AReproductorCarrera : public AActor
{
	GENERATED_BODY()

public:
	AReproductorCarrera();
	virtual void Tick(float DeltaSeconds) override;

	void Empezar(ACarreraVehiculo* Foco);
	void Terminar();
	bool EstaReproduciendo() const { return bReproduciendo; }
	/** Cambia el coche seguido (+1 / -1 por la lista de coches grabados). */
	void CambiarFoco(int32 Delta);
	ACarreraVehiculo* GetFoco() const;
	float GetProgreso() const;
	FString GetNombrePlano() const;

private:
	enum class EPlano : uint8 { Television, Helicoptero, ABordo, Lateral };

	struct FPistaCoche
	{
		TWeakObjectPtr<ACarreraVehiculo> Coche;
		TArray<FMuestraRepeticion> Muestras;
	};

	void Grabar();
	void Congelar();
	bool Muestrear(const FPistaCoche& Pista, float T, FMuestraRepeticion& Out) const;
	void PrepararCamarasTV();
	int32 ElegirCamaraTV(const FVector& Pos) const;
	bool Tapada(const FVector& Desde, const FVector& Hasta) const;
	void SiguientePlano(const FMuestraRepeticion& M);
	void MoverCamara(const FMuestraRepeticion& M, float Dt);

	TArray<FPistaCoche> Pistas;
	float ProximaMuestra = 0.f;
	float FinFoco = -1.f;           // momento en que el coche seguido cruzo la meta por ultima vez

	bool bReproduciendo = false;
	int32 IndiceFoco = 0;
	float Inicio = 0.f;
	float Fin = 0.f;
	float Tiempo = 0.f;

	UPROPERTY() TObjectPtr<ACameraActor> Camara;
	TArray<FVector> CamarasTV;
	TArray<int32> IndiceTrazadoTV;
	EPlano Plano = EPlano::Television;
	int32 CamaraTV = -1;
	int32 PasoGuion = 0;
	float TiempoPlano = 0.f;
	float ProximaComprobacion = 0.f;
	FVector PosSuave = FVector::ZeroVector;
	FRotator RotSuave = FRotator::ZeroRotator;
	float FOVSuave = 50.f;
};
