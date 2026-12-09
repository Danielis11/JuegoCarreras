#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CicloDia.generated.h"

class ADirectionalLight;

/**
 * Mueve el sol y la luna segun la hora y enciende las farolas / faros de noche.
 * Colocalo en el mapa y asigna Sol y Luna (dos Directional Light movibles).
 * Cambia "Hora" en el panel de detalles para previsualizar en el editor.
 */
UCLASS()
class JUEGOCARRERAS_API ACicloDia : public AActor
{
	GENERATED_BODY()

public:
	ACicloDia();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo")
	TObjectPtr<ADirectionalLight> Sol;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo")
	TObjectPtr<ADirectionalLight> Luna;

	/** Hora actual (0-24). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo", meta = (ClampMin = "0", ClampMax = "24"))
	float Hora = 13.f;

	/** Si es true el tiempo avanza solo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo")
	bool bCicloActivo = false;

	/** Minutos reales que dura un dia completo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo", meta = (ClampMin = "0.5"))
	float DuracionDiaMinutos = 12.f;

	/** Usa la hora elegida en el menu (si la carrera viene del menu). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ciclo")
	bool bUsarSeleccionDelMenu = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luz")
	float IntensidadSol = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luz")
	float IntensidadLuna = 3.f;

	/** Direccion horizontal por la que sale el sol. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luz")
	float OrientacionYaw = 35.f;

	UFUNCTION(BlueprintCallable, Category = "Ciclo")
	void SetHora(float NuevaHora);

	UFUNCTION(BlueprintPure, Category = "Ciclo")
	bool EsDeNoche() const;

	/** Devuelve el ciclo del mundo (o nullptr si no hay). */
	static ACicloDia* Buscar(const UWorld* World);

protected:
	virtual void BeginPlay() override;

private:
	void AplicarHora();
	void ActualizarLuces(bool bForzar);

	bool bNocheAnterior = false;
	/** Exposicion automatica minima (EV100) de noche: sin ella la camara se aclara mucho y el asfalto
	 *  iluminado por los focos sale blanco. De dia se deja la del mapa. */
	UPROPERTY(EditAnywhere, Category = "Luz")
	float ExposicionMinNoche = 4.0f;
	TMap<TWeakObjectPtr<class APostProcessVolume>, float> ExposicionMinDia;
	/** Cielo cubierto de lluvia: menos sol, luz gris y focos de la pista encendidos. */
	bool bLluvia = false;
	bool bLucesIniciadas = false;
};
