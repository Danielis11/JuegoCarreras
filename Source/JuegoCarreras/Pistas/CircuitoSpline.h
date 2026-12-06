#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CircuitoSpline.generated.h"

class USplineComponent;
class UStaticMesh;
class UMaterialInterface;
class UInstancedStaticMeshComponent;
class UHierarchicalInstancedStaticMeshComponent;

/**
 * Circuito editable: mueve los puntos de la spline (seleccionala y arrastra; Alt+arrastrar duplica un punto)
 * y la pista, barreras, arboles, farolas y arco de meta se regeneran solos.
 * Despues pulsa "Generar Elementos Carrera" en el panel de detalles para recolocar checkpoints y salida.
 */
UCLASS()
class JUEGOCARRERAS_API ACircuitoSpline : public AActor
{
	GENERATED_BODY()

public:
	ACircuitoSpline();

	virtual void OnConstruction(const FTransform& Transform) override;

	// ---------------- Pista ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	TObjectPtr<UStaticMesh> MallaPista;

	/** Material del asfalto (sustituye la ranura IndiceMaterialAsfalto de la malla). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	TObjectPtr<UMaterialInterface> MaterialAsfalto;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	int32 IndiceMaterialAsfalto = 1;

	/** 1 = 10 m de ancho. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista", meta = (ClampMin = "0.5", ClampMax = "4"))
	float EscalaAncho = 1.3f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista", meta = (ClampMin = "200"))
	float LargoSegmento = 1000.f;

	/** Altura de la superficie de la pista sobre la spline (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pista")
	float AlturaSuperficie = 3.f;

	// ---------------- Barreras ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barreras")
	bool bBarreras = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barreras")
	TObjectPtr<UStaticMesh> MallaBloque;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barreras")
	TObjectPtr<UMaterialInterface> MaterialBarrera;

	/** Distancia entre el borde de la pista y la barrera (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Barreras", meta = (ClampMin = "0"))
	float SeparacionBarrera = 350.f;

	// ---------------- Decorado ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	int32 Semilla = 7;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado", meta = (ClampMin = "0", ClampMax = "3000"))
	int32 NumeroArboles = 450;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado", meta = (ClampMin = "0", ClampMax = "5000"))
	int32 NumeroArbustos = 600;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado", meta = (ClampMin = "0", ClampMax = "1000"))
	int32 NumeroRocas = 70;

	/** Hasta donde se reparte el decorado alrededor del circuito (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	float MargenDecorado = 15000.f;

	/** Distancia minima de arboles y rocas a la barrera (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	float DistanciaLibre = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UStaticMesh> MallaTronco;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UStaticMesh> MallaCopaPino;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UStaticMesh> MallaCopaRedonda;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UStaticMesh> MallaArbusto;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UStaticMesh> MallaRoca;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UMaterialInterface> MaterialTronco;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Decorado")
	TObjectPtr<UMaterialInterface> MaterialHojas;

	// ---------------- Farolas ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farolas")
	bool bFarolas = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farolas", meta = (ClampMin = "1000"))
	float DistanciaFarolas = 4500.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farolas")
	float IntensidadFarola = 6000.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farolas")
	TObjectPtr<UMaterialInterface> MaterialPoste;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Farolas")
	TObjectPtr<UMaterialInterface> MaterialLampara;

	// ---------------- Meta ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Meta")
	TObjectPtr<UMaterialInterface> MaterialMeta;

	// ---------------- Carrera ----------------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrera", meta = (ClampMin = "2", ClampMax = "64"))
	int32 NumeroCheckpoints = 10;

	/** Coloca checkpoints y el Player Start a lo largo de la spline (borra los anteriores). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "Carrera")
	void GenerarElementosCarrera();

	/** Enciende o apaga las farolas (lo llama ACicloDia). */
	UFUNCTION(BlueprintCallable, Category = "Farolas")
	void SetLucesEncendidas(bool bEncendidas);

	UFUNCTION(BlueprintPure, Category = "Pista")
	float GetAnchoPista() const;

	UFUNCTION(BlueprintPure, Category = "Pista")
	USplineComponent* GetRuta() const { return Ruta; }

	/** Cambia el trazado (puntos en metros, Z = altura) y reconstruye la pista. */
	UFUNCTION(BlueprintCallable, Category = "Pista")
	void EstablecerTrazado(const TArray<FVector>& PuntosMetros);

	/** Medio ancho del asfalto en cm (EscalaAncho 1 = 10 m de ancho). */
	float GetMedioAnchoAsfalto() const { return EscalaAncho * 500.f; }

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Componentes")
	TObjectPtr<USplineComponent> Ruta;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UInstancedStaticMeshComponent> Barreras;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UInstancedStaticMeshComponent> Postes;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UInstancedStaticMeshComponent> Lamparas;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UInstancedStaticMeshComponent> ArcoMeta;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UInstancedStaticMeshComponent> PancartaMeta;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Troncos;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CopasPino;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> CopasRedondas;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Arbustos;

	UPROPERTY(VisibleAnywhere, Category = "Componentes")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Rocas;

	/** Actores creados por GenerarElementosCarrera. */
	UPROPERTY(VisibleInstanceOnly, Category = "Carrera")
	TArray<TObjectPtr<AActor>> ElementosGenerados;

private:
	void ConstruirPista();
	void ConstruirBarreras();
	void ConstruirFarolas();
	void ConstruirArcoMeta();
	void ConstruirDecorado();

	/** Transform (local al actor) que deja la malla centrada en XY y apoyada en Z. */
	static FTransform TransformApoyado(const UStaticMesh* Malla, const FVector& Punto, float Yaw, const FVector& Escala);
	static FTransform TransformCentrado(const UStaticMesh* Malla, const FVector& Centro, float Yaw, const FVector& Escala);

	void PuntoEnRuta(float Distancia, FVector& OutPos, FVector& OutDir, FVector& OutDerecha) const;
};
