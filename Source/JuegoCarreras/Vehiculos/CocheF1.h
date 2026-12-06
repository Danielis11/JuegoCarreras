#pragma once

#include "CoreMinimal.h"
#include "Vehiculos/CocheVariedad.h"
#include "Vehiculos/CarreraRuedas.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CocheF1.generated.h"

class UPhysicsAsset;

/** Neumatico delantero de F1: estrecho, mucho agarre, suspension muy dura y corta. */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaF1Delantera : public UCarreraRuedaDelantera
{
	GENERATED_BODY()
public:
	UCarreraRuedaF1Delantera();
};

/** Neumatico trasero de F1: mas ancho, recibe el motor. */
UCLASS()
class JUEGOCARRERAS_API UCarreraRuedaF1Trasera : public UCarreraRuedaTrasera
{
	GENERATED_BODY()
public:
	UCarreraRuedaF1Trasera();
};

/**
 * Monoplaza de F1. Las mallas salen de Importar/F1/*.glb (Sketchfab, CC-BY) convertidas con
 * Scripts/blender/preparar_f1.py e importadas con Scripts/importar_f1.py en /Game/F1.
 *   - ~800 kg, motor de 13.000 rpm, 8 marchas, propulsion trasera
 *   - carga aerodinamica alta: cuanto mas rapido, mas se pega al suelo
 *   - centro de masa muy bajo, direccion rapida y frenos muy potentes
 */
UENUM(BlueprintType)
enum class ENeumaticoF1 : uint8
{
	Blando,
	Medio,
	Duro
};

UCLASS(Abstract)
class JUEGOCARRERAS_API ACocheF1 : public ACocheVariedad
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;

	// ---------- DRS ----------

	UFUNCTION(BlueprintPure, Category = "F1")
	bool IsDRSAbierto() const { return bDRSAbierto; }

	/** El DRS se puede abrir a partir de esta velocidad (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "F1")
	float VelocidadMinimaDRS = 100.f;

	// ---------- Neumaticos ----------

	UFUNCTION(BlueprintPure, Category = "F1")
	ENeumaticoF1 GetNeumatico() const { return Neumatico; }

	/** El que se pondra en la proxima parada. */
	UFUNCTION(BlueprintPure, Category = "F1")
	ENeumaticoF1 GetNeumaticoBoxes() const { return NeumaticoBoxes; }

	/** 0 = nuevos, 1 = gastados del todo. */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetDesgaste() const { return Desgaste; }

	/** Multiplicador de agarre actual por compuesto y desgaste. */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetFactorAgarre() const;

	static FText NombreNeumatico(ENeumaticoF1 N);
	static FLinearColor ColorNeumatico(ENeumaticoF1 N);

	// ---------- Pinchazo ----------

	/** Rueda pinchada (0-3) o -1. */
	UFUNCTION(BlueprintPure, Category = "F1")
	int32 GetRuedaPinchada() const { return RuedaPinchada; }

	UFUNCTION(BlueprintPure, Category = "F1")
	bool IsPinchado() const { return RuedaPinchada >= 0; }

	/** Pincha una rueda: pierde agarre, el coche se hunde de ese lado y salen chispas. */
	UFUNCTION(BlueprintCallable, Category = "F1")
	void Pinchar(int32 Rueda);

	/** Se puede pinchar con los neumaticos destrozados o en un choque fuerte. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "F1")
	bool bPinchazos = true;

	/** Con el limitador del carril de boxes activo. */
	UFUNCTION(BlueprintPure, Category = "F1")
	bool IsLimitadorBoxes() const { return bLimitadorBoxes; }

	// ---------- Boxes ----------

	void SetEnZonaBoxes(bool bDentro) { bEnZonaBoxes = bDentro; }

	UFUNCTION(BlueprintPure, Category = "F1")
	bool IsEnZonaBoxes() const { return bEnZonaBoxes; }

	UFUNCTION(BlueprintPure, Category = "F1")
	bool IsEnParada() const { return bEnParada; }

	/** Segundos que faltan para terminar el cambio de neumaticos. */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetSegundosParada() const;

	/** Segundos desde que termino la ultima parada (-1 si no ha parado). */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetSegundosDesdeParada() const;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "F1")
	float DuracionParada = 2.6f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "F1")
	int32 NumeroParadas = 0;

	/** Control de estabilidad: frena el giro sobre si mismo cuando la cola se va (0 = apagado, 1 = normal, 2 = fuerte). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "F1|Manejo")
	float AyudaEstabilidad = 1.f;

	/** Agarre extra del eje trasero respecto al delantero (mas = menos sobreviraje). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "F1|Manejo")
	float AgarreTraseroExtra = 1.15f;

	/** Angulo entre hacia donde apunta el coche y hacia donde va, en grados (positivo = derrapa hacia la derecha). */
	UFUNCTION(BlueprintPure, Category = "F1|Manejo")
	float GetAnguloDeriva() const;

protected:
	void ConfigurarF1(const TCHAR* Malla, float RadioRuedaCm, const FVector& Cabina, const FVector& TCam);

	virtual void BeginPlay() override;
	virtual void AlternarDRS() override;
	virtual void ElegirNeumatico(int32 Tipo) override;

	void AplicarAerodinamica();
	void AplicarAgarre();
	void CrearLuces();
	void ActualizarLuces(float DeltaSeconds);
	void ActualizarEfectosNeumaticos();
	void Reparar();

	UFUNCTION()
	void AlChocarF1(AActor* Propio, AActor* Otro, FVector Impulso, const FHitResult& Hit);

	// Luz de lluvia (centro, bajo el aleron) y LEDs de las derivas del aleron trasero
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> LuzLluvia;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> LedIzquierdo;
	UPROPERTY() TObjectPtr<class UStaticMeshComponent> LedDerecho;
	UPROPERTY() TObjectPtr<class UPointLightComponent> BrilloFreno;
	UPROPERTY() TObjectPtr<class UMaterialInstanceDynamic> MatLuces;
	UPROPERTY() TObjectPtr<class UMaterialInterface> MaterialLuz;
	UPROPERTY() TObjectPtr<class UStaticMesh> MallaLuz;
	UPROPERTY() TObjectPtr<class UMaterialInterface> MaterialBasico;
	UPROPERTY() TObjectPtr<class UStaticMesh> MallaCilindro;

	// Animacion del cambio de neumaticos en boxes (sin mecanicos): la rueda vieja sale y entra la nueva
	UPROPERTY() TArray<TObjectPtr<class USceneComponent>> PivotesCambio;      // por rueda: [2i] vieja, [2i+1] nueva
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> MatsBanda; // banda de color del compuesto
	TArray<FVector> PosRuedasParada;
	TArray<float> LadoRuedas;
	bool bAnimCambio = false;
	void CrearPiezasCambio();
	void EmpezarCambioNeumaticos();
	void ActualizarCambioNeumaticos();
	void TerminarCambioNeumaticos();
	void SetRuedasVisibles(bool bVisibles);
	TArray<int32> MaterialesRueda;
	bool bRuedasOcultas = false;
	// humo de neumatico gastado y chispas de llanta pinchada
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Humo;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Chispas;
	UPROPERTY() TObjectPtr<class UParticleSystem> SistemaHumo;
	UPROPERTY() TObjectPtr<class UParticleSystem> SistemaChispas;

	int32 RuedaPinchada = -1;
	TArray<float> RadioOriginal;
	float BrilloActual = 0.f;
	bool bLimitadorBoxes = false;
	float ProximaTiradaPinchazo = 0.f;

	float DragNormal = 0.55f;
	float CargaNormal = 2.2f;
	float DragDRS = 0.3f;
	float CargaDRS = 1.45f;

	bool bDRSAbierto = false;
	ENeumaticoF1 Neumatico = ENeumaticoF1::Medio;
	ENeumaticoF1 NeumaticoBoxes = ENeumaticoF1::Duro;
	float Desgaste = 0.f;
	float ProximoAgarre = 0.f;
	bool bEnZonaBoxes = false;
	bool bEnParada = false;
	float FinParada = 0.f;
	float FinUltimaParada = -1.f;
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1Audi : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Audi();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1RB22 : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1RB22();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1Concept : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Concept();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1Ferrari : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Ferrari();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1W17 : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1W17();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1AMR23 : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1AMR23();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1Generico : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Generico();
};

/** Utilidades para los scripts de Python del editor. */
UCLASS()
class JUEGOCARRERAS_API UHerramientasF1 : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()
public:
	/**
	 * Deja el asset de fisica como el de un vehiculo Chaos: un solo cuerpo en el hueso raiz con una caja
	 * (Centro y Medidas en cm, relativas al hueso), sin cuerpos en las ruedas ni restricciones.
	 */
	UFUNCTION(BlueprintCallable, Category = "F1")
	static FString PrepararFisicaVehiculo(UPhysicsAsset* Fisica, FName HuesoRaiz, FVector Centro, FVector Medidas);
};
