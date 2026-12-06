#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CarreraCheckpoint.generated.h"

class UBoxComponent;
class UArrowComponent;

/**
 * Puerta invisible que el coche debe cruzar en orden.
 * Coloca varios en la pista: Indice 0 = linea de salida/meta, luego 1, 2, 3...
 * La flecha indica hacia donde mirara el coche al reaparecer aqui (tecla R).
 */
UCLASS()
class JUEGOCARRERAS_API ACarreraCheckpoint : public AActor
{
	GENERATED_BODY()

public:
	ACarreraCheckpoint();

	/** Orden en la vuelta. 0 = salida / meta. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Carrera", meta = (ClampMin = "0"))
	int32 Indice = 0;

	UFUNCTION(BlueprintPure, Category = "Carrera")
	bool EsMeta() const { return Indice == 0; }

	UFUNCTION(BlueprintPure, Category = "Carrera")
	FTransform GetTransformReaparicion() const;

	/** Ajusta el ancho de la puerta (medio ancho en cm). */
	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void SetMedioAncho(float MedioAncho);

	UFUNCTION(BlueprintPure, Category = "Carrera")
	float GetMedioAncho() const;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carrera")
	TObjectPtr<UBoxComponent> Zona;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Carrera")
	TObjectPtr<UArrowComponent> Flecha;

private:
	UFUNCTION()
	void AlEntrar(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp,
		int32 IndiceCuerpo, bool bBarrido, const FHitResult& Hit);
};
