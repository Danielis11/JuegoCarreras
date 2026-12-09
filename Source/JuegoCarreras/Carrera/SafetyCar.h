#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SafetyCar.generated.h"

/**
 * Coche de seguridad: deportivo con barra de luces naranjas en el techo. No tiene fisica: el GameMode lo
 * lleva por la linea del trazado a ritmo de safety car y el pelotón se ordena detras (ver ACarreraGameMode).
 */
UCLASS()
class JUEGOCARRERAS_API ASafetyCar : public AActor
{
	GENERATED_BODY()

public:
	ASafetyCar();
	virtual void Tick(float DeltaSeconds) override;

	/** Luces encendidas (desplegado) o apagadas (entra en boxes esta vuelta). */
	void SetLuces(bool bEncendidas) { bLuces = bEncendidas; }

private:
	UPROPERTY() TObjectPtr<class USkeletalMeshComponent> Carroceria;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> Barra;
	UPROPERTY() TArray<TObjectPtr<class UPointLightComponent>> Destellos;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> MatsBarra;
	UPROPERTY() TObjectPtr<class UMaterialInterface> MaterialLuz;
	bool bLuces = true;
};
