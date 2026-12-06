#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SenalPista.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * Cartel junto a la pista: "150 / 100 / 50" antes de una curva (punto de frenada)
 * o flechas ">>>" en la curva. Lo coloca el GameMode (ColocarSenalesFrenado); tambien se puede poner a mano.
 * El frente mira hacia -X: hacia los coches que llegan.
 */
UCLASS()
class JUEGOCARRERAS_API ASenalPista : public AActor
{
	GENERATED_BODY()

public:
	ASenalPista();

	/** Texto, color del panel y del texto, y ancho del panel (cm). */
	UFUNCTION(BlueprintCallable, Category = "Senal")
	void Configurar(const FString& Texto, FLinearColor ColorPanel, FLinearColor ColorTexto, float Ancho = 140.f);

	/** Baja el cartel hasta el suelo (traza hacia abajo). */
	UFUNCTION(BlueprintCallable, Category = "Senal")
	void PegarAlSuelo();

protected:
	UPROPERTY(VisibleAnywhere, Category = "Senal") TObjectPtr<USceneComponent> Raiz;
	UPROPERTY(VisibleAnywhere, Category = "Senal") TObjectPtr<UStaticMeshComponent> Poste;
	UPROPERTY(VisibleAnywhere, Category = "Senal") TObjectPtr<UStaticMeshComponent> Panel;
	UPROPERTY(VisibleAnywhere, Category = "Senal") TObjectPtr<UTextRenderComponent> Texto;
	UPROPERTY() TObjectPtr<UMaterialInterface> MaterialBase;

private:
	void ColocarPiezas(float Ancho);
};
