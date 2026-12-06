#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ExhibidorCoche.generated.h"

class ACarreraVehiculo;
class UStaticMeshComponent;
struct FInfoCoche;

/** Plataforma giratoria del menu: muestra el coche seleccionado. */
UCLASS()
class JUEGOCARRERAS_API AExhibidorCoche : public AActor
{
	GENERATED_BODY()

public:
	AExhibidorCoche();

	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	void MostrarCoche(const FInfoCoche& Info);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Exhibidor")
	float VelocidadGiro = 18.f;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<USceneComponent> Raiz;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<UStaticMeshComponent> Plataforma;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<USceneComponent> Giratorio;

	/** Aro de neon bajo el borde de la plataforma. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<UStaticMeshComponent> Anillo;

	/** Luces de contorno de color (cian y naranja), fijas: el coche gira entre ellas. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<class UPointLightComponent> LuzCian;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Exhibidor")
	TObjectPtr<class UPointLightComponent> LuzNaranja;

private:
	UPROPERTY() TObjectPtr<ACarreraVehiculo> CocheMostrado;
	UPROPERTY() TObjectPtr<UMaterialInterface> MaterialLuz;
	UPROPERTY() TObjectPtr<UMaterialInterface> MaterialBase;
	float Tiempo = 0.f;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> MatAnillo;
};
