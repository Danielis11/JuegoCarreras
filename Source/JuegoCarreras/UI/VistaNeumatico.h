#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "VistaNeumatico.generated.h"

class UStaticMeshComponent;
class USceneCaptureComponent2D;
class UTextureRenderTarget2D;
class UPointLightComponent;

/**
 * Rueda 3D girando que se captura a una textura para la ficha del compuesto en la parada.
 * Vive lejos, bajo el circuito, y solo captura mientras la ficha esta visible.
 * Modelo: "F1 TYRES PACK 2022" de zordew (Sketchfab, CC-BY 4.0), con texturas propias sin marcas.
 */
UCLASS()
class JUEGOCARRERAS_API AVistaNeumatico : public AActor
{
	GENERATED_BODY()

public:
	AVistaNeumatico();

	virtual void Tick(float DeltaSeconds) override;

	/** 0 blando .. 4 lluvia extrema. */
	void SetCompuesto(int32 Indice);
	void SetActiva(bool bActiva);
	UTextureRenderTarget2D* GetTextura() const { return Textura; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Raiz;
	UPROPERTY() TObjectPtr<USceneComponent> Giro;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Piezas;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Cubierta;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> Captura;
	UPROPERTY() TObjectPtr<UPointLightComponent> LuzClave;
	UPROPERTY() TObjectPtr<UPointLightComponent> LuzRelleno;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> Textura;
	UPROPERTY() TArray<TObjectPtr<UMaterialInterface>> Materiales;

	int32 Compuesto = -1;
	bool bActiva = false;
	float Angulo = 0.f;
};
