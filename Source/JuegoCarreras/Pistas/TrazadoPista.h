#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TrazadoPista.generated.h"

class USplineComponent;

/**
 * Linea central de un circuito que no es ACircuitoSpline (p. ej. el Drift Track importado).
 * La usan el minimapa y los carteles de frenado. Se crea con Scripts/trazado_drift.py.
 */
UCLASS()
class JUEGOCARRERAS_API ATrazadoPista : public AActor
{
	GENERATED_BODY()

public:
	ATrazadoPista();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Trazado")
	TObjectPtr<USplineComponent> Linea;

	/** Medio ancho del asfalto (cm): los carteles se ponen un poco por fuera. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trazado")
	float MedioAnchoAsfalto = 600.f;

	/** true = es el carril de boxes (linea abierta: de la entrada a la salida), no el circuito. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Trazado")
	bool bEsCarrilBoxes = false;

	/** Puntos en cm, en el orden de carrera (circuito cerrado; abierto si es el carril de boxes). */
	UFUNCTION(BlueprintCallable, Category = "Trazado")
	void EstablecerPuntos(const TArray<FVector>& Puntos);

	/**
	 * Linea central del circuito del mundo, muestreada cada Paso cm: ATrazadoPista, si no ACircuitoSpline,
	 * y si no los checkpoints en orden. Devuelve false si no hay nada.
	 */
	static bool ObtenerTrazado(UWorld* Mundo, TArray<FVector>& OutPuntos, float& OutMedioAncho, float Paso = 500.f);

	/** Carril de boxes del mundo (de la entrada a la salida), muestreado cada Paso cm. false si no hay. */
	static bool ObtenerCarrilBoxes(UWorld* Mundo, TArray<FVector>& OutPuntos, float Paso = 400.f);
};
