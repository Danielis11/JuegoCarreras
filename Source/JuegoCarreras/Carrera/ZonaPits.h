#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ZonaPits.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UTextRenderComponent;
class ACarreraVehiculo;
class UMaterialInstanceDynamic;

/**
 * Box de parada en boxes: rectangulo amarillo pintado en la pista. Un F1 que se detiene dentro
 * cambia los neumaticos (los elegidos con 1/2/3). El GameMode lo coloca solo en la recta de meta
 * cuando se corre con un F1; tambien se puede colocar a mano en el mapa.
 */
UCLASS()
class JUEGOCARRERAS_API AZonaPits : public AActor
{
	GENERATED_BODY()

public:
	AZonaPits();

	/** Tamano del box (cm): X = largo, Y = ancho. */
	UFUNCTION(BlueprintCallable, Category = "Boxes")
	void SetTamano(float Largo, float Ancho);

	/** Box de un coche concreto: solo ese coche para aqui. Etiqueta pintada en el suelo y color del borde. */
	void SetDueno(const ACarreraVehiculo* Coche, const FString& Etiqueta, const FLinearColor& Color);
	/** Box sin dueño todavia (en gris hasta que se reparta). */
	void SetLibre();
	const ACarreraVehiculo* GetDueno() const { return Dueno.Get(); }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boxes")
	TObjectPtr<UBoxComponent> Zona;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boxes")
	TObjectPtr<UStaticMeshComponent> Pintura;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boxes")
	TObjectPtr<UTextRenderComponent> Letrero;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Boxes")
	TObjectPtr<UTextRenderComponent> LetreroSuelo;

private:
	TWeakObjectPtr<const ACarreraVehiculo> Dueno;
	bool bConDueno = false;
	FLinearColor ColorPintura = FLinearColor(1.f, 0.72f, 0.02f);
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> MatPintura;
	bool EsMio(const AActor* Otro) const;

	UFUNCTION()
	void AlEntrar(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp,
		int32 IndiceCuerpo, bool bBarrido, const FHitResult& Hit);

	UFUNCTION()
	void AlSalir(UPrimitiveComponent* Componente, AActor* Otro, UPrimitiveComponent* OtroComp, int32 IndiceCuerpo);

	void PegarAlSuelo();
};
