#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LucesPista.generated.h"

class UInstancedStaticMeshComponent;
class USpotLightComponent;
class UMaterialInstanceDynamic;

/**
 * Torres de iluminacion a lo largo del circuito (alternando lados, detras de muros y vallas).
 * Se construyen al empezar la partida siguiendo el trazado (ATrazadoPista) y las enciende ACicloDia
 * al anochecer. El GameMode crea una si el mapa no tiene ninguna.
 */
UCLASS()
class JUEGOCARRERAS_API ALucesPista : public AActor
{
	GENERATED_BODY()

public:
	ALucesPista();

	/** Distancia entre torres (cm), alternando lado izquierdo y derecho. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	float Separacion = 5000.f;

	/** Distancia maxima desde el borde del asfalto a la torre (cm), si no hay un muro antes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	float DistanciaBorde = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	float AlturaTorre = 1700.f;

	/** Intensidad de cada foco (candelas). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	float Intensidad = 9000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	float Alcance = 6500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Luces")
	FLinearColor ColorLuz = FLinearColor(1.f, 0.92f, 0.8f);

	UFUNCTION(BlueprintCallable, Category = "Luces")
	void SetEncendidas(bool bEncendidas);

	int32 GetNumeroTorres() const { return Focos.Num(); }

protected:
	virtual void BeginPlay() override;

private:
	void Construir();
	void AnadirTorre(const FVector& Base, const FVector& HaciaPista);

	UPROPERTY(VisibleAnywhere, Category = "Luces")
	TObjectPtr<UInstancedStaticMeshComponent> Postes;

	UPROPERTY(VisibleAnywhere, Category = "Luces")
	TObjectPtr<UInstancedStaticMeshComponent> Cabezas;

	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> Focos;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> MatCabeza;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> MaterialLuz;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> MaterialPoste;

	bool bEncendidas = false;
};
