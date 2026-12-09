#pragma once

#include "CoreMinimal.h"
#include "Vehiculos/CocheVariedad.h"
#include "Vehiculos/CarreraRuedas.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CocheF1.generated.h"

class UPhysicsAsset;
class ACocheF1;

/** Coloca las ruedas del pack despues de evaluar la animacion del fotograma (sin retraso), con un giro visual propio. */
UCLASS()
class JUEGOCARRERAS_API UGiroRuedasF1 : public UActorComponent
{
	GENERATED_BODY()
public:
	UGiroRuedasF1();
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
};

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
	Duro,
	Intermedio,
	Lluvia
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
	/** Pone las ruedas del pack de neumaticos (en carrera se hace solo; el exhibidor del menu lo llama). */
	void MontarRuedasPack() { if (!bRuedasPackHechas) { bRuedasPackHechas = true; CrearRuedasPack(); } }

	/** El que se pondra en la proxima parada. */
	UFUNCTION(BlueprintPure, Category = "F1")
	ENeumaticoF1 GetNeumaticoBoxes() const { return NeumaticoBoxes; }

	/** 0 = nuevos, 1 = gastados del todo. */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetDesgaste() const { return Desgaste; }

	/** Multiplicador de agarre actual por compuesto y desgaste. */
	UFUNCTION(BlueprintPure, Category = "F1")
	float GetFactorAgarre() const;
	bool EsPistaMojada() const { return bPistaMojada; }
	/** Neumatico que conviene en estas condiciones al parar (los bots alternan). */
	static bool EsDeLluvia(ENeumaticoF1 N) { return N == ENeumaticoF1::Intermedio || N == ENeumaticoF1::Lluvia; }

	static FText NombreNeumatico(ENeumaticoF1 N);
	/** Agarre relativo (1 = medio en seco) y desgaste por km del compuesto, en seco o en mojado. */
	static float AgarreBase(ENeumaticoF1 N, bool bMojado);
	static float DesgasteBase(ENeumaticoF1 N, bool bMojado);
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

	// ---------- Parada interactiva (jugador) ----------
	// Fase 0: elegir compuesto (1/2/3) y confirmar con ESPACIO. Fase 1: por cada rueda, pulsar ESPACIO
	// cuando el marcador pase por la zona verde (acierto = rueda rapida, fallo = tuerca atascada).
	// Fase 2: "¡SAL!" y el coche se suelta.

	bool IsParadaInteractiva() const { return bEnParada && bParadaInteractiva; }
	int32 GetFaseParada() const { return FaseParada; }
	int32 GetRuedaParada() const { return RuedaParada; }
	/** Posicion del marcador (0..1) en la barra de la rueda actual. */
	float GetMarcadorParada() const;
	float GetZonaParadaCentro() const { return ZonaParadaCentro; }
	static constexpr float AnchoZonaParada = 0.18f;
	/** 0 pendiente, 1 en curso, 2 perfecta, 3 lenta. */
	int32 GetEstadoRueda(int32 R) const { return EstadoRuedas.IsValidIndex(R) ? EstadoRuedas[R] : 0; }
	/** Segundos que lleva la parada actual. */
	float GetCronoParada() const;
	/** Duracion de la ultima parada terminada (s), o 0. */
	float GetUltimoTiempoParada() const { return UltimoTiempoParada; }
	/** ESPACIO / boton A durante la parada. */
	void PulsarAccionParada();
	/** Ultimo comentario del equipo ("¡PERFECTO!", "¡TUERCA ATASCADA!") y cuando se dijo. */
	const FString& GetComentarioParada() const { return ComentarioParada; }
	float GetTiempoComentarioParada() const { return TiempoComentarioParada; }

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
	/** DRS: aleta superior del aleron trasero (malla <coche>_Aleta) que gira al abrir el DRS. */
	void CrearAleta();
	void ActualizarAleta(float Dt);
	void ActualizarLuces(float DeltaSeconds);
	/** Sonido de motor: tres bucles de grabaciones reales (bajo, medio, alto) mezclados y afinados con las rpm. */
	void ActualizarSonido(float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> SonidosMotor;
	UPROPERTY() TArray<TObjectPtr<class UAudioComponent>> CapasMotor;
	float GasSonido = 0.f;
	// efectos: chirrido de gomas, vibracion de pianos y pistola de boxes (Scripts/generar_sonidos.py)
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> SonidosMotorV10;   // segundo juego (otro motor de las grabaciones)
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> SonidosCambio;     // subidas de marcha (corte de encendido)
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> SonidosReduccion;  // reducciones con golpe de gas
	UPROPERTY() TArray<TObjectPtr<class USoundBase>> SonidosPetardeo;   // escape con el gas levantado
	UPROPERTY() TObjectPtr<class USoundBase> SonidoFreno;
	UPROPERTY() TObjectPtr<class UAudioComponent> AudioFreno;
	int32 MarchaSonido = 0;
	float CorteCambio = 0.f;      // segundos que le quedan al bajon de volumen del corte de encendido
	float ProximoPetardeo = 0.f;
	float NivelFreno = 0.f;
	float KmhSonidoAntes = 0.f;
	void SonidoSuelto(const TArray<TObjectPtr<class USoundBase>>& Lista, float Volumen, float Distancia);
	UPROPERTY() TObjectPtr<class USoundBase> SonidoDerrape;
	UPROPERTY() TObjectPtr<class USoundBase> SonidoPiano;
	UPROPERTY() TObjectPtr<class USoundBase> SonidoPistola;
	UPROPERTY() TObjectPtr<class UAudioComponent> AudioDerrape;
	UPROPERTY() TObjectPtr<class UAudioComponent> AudioPiano;
	class UAudioComponent* CrearAudio(class USoundBase* Sonido, float Distancia);
	TArray<float> SuspensionAntes;
	float VibracionSuelo = 0.f;
	float NivelDerrape = 0.f;
	float NivelPiano = 0.f;
	// vibracion del mando del jugador (pianos, derrapes y golpes)
	void ActualizarVibracion(float DeltaSeconds);
	uint64 HandleVibracion = 0;
	float GolpeVibracion = 0.f;
	int32 PistolazosPendientes = 0;
	float ProximoPistolazo = 0.f;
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

	// Ruedas del pack "F1 TYRES PACK 2022" (cubierta con el color del compuesto, llanta, buje, freno y tornillos)
	// en lugar de las ruedas de cada modelo: se ocultan las secciones de rueda de la malla y se colocan estas
	// en cada hueso de rueda, con su giro, direccion y suspension.
	UPROPERTY() TArray<TObjectPtr<class UStaticMesh>> MallasRuedaPack;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInterface>> MatsCompuestoPack;
	UPROPERTY() TArray<TObjectPtr<class USceneComponent>> PivotesRuedaPack;
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> CubiertasPack;
	bool bRuedasPackHechas = false;
	bool bOcultarPorHueso = false;
	int32 CompuestoPintado = -1;
	void CrearRuedasPack();
	void ActualizarRuedasPack();
public:
	/** Llamado por UGiroRuedasF1 tras la animacion: posicion y direccion del hueso, giro visual limitado. */
	void ColocarRuedasPack(float DeltaTime);
private:
	TArray<FName> HuesosRuedaPack;
	TArray<float> GiroVisual;
	UPROPERTY() TObjectPtr<UGiroRuedasF1> GiroRuedas;
	TArray<int32> MaterialesRueda;
	bool bRuedasOcultas = false;
	// humo de neumatico gastado y chispas de llanta pinchada
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Humo;
	UPROPERTY() TObjectPtr<class UParticleSystemComponent> Chispas;
	UPROPERTY() TObjectPtr<class UParticleSystem> SistemaHumo;
	UPROPERTY() TObjectPtr<class UParticleSystem> SistemaChispas;
	// spray de agua detras del coche (pista mojada)
	// estelas (a lo largo, una por rueda trasera) y cortinas (de cara atras, a varias distancias) con
	// el material M_SprayAgua: ruido que se desplaza y se desvanece en los bordes
	void CrearSpray(const FVector& RuedaTrasera, float Suelo);
	void ActualizarSpray(float DeltaSeconds);
	UPROPERTY() TArray<TObjectPtr<class UStaticMeshComponent>> PlanosSpray;
	UPROPERTY() TArray<TObjectPtr<class UMaterialInstanceDynamic>> MatsSpray;
	UPROPERTY() TObjectPtr<class UMaterialInterface> MaterialSpray;
	UPROPERTY() TObjectPtr<class UStaticMesh> MallaPlano;
	FVector RuedaSpray = FVector::ZeroVector;
	float SueloSpray = 0.f;
	float NivelSpray = 0.f;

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
	UPROPERTY() TObjectPtr<class UStaticMesh> MallaAleta;
	UPROPERTY() TObjectPtr<class USceneComponent> BisagraAleta;
	/** 0 = cerrada, 1 = abierta (animada). */
	float AperturaAleta = 0.f;
	/** Grados que gira la aleta abierta. */
	float AnguloAleta = 28.f;
	ENeumaticoF1 Neumatico = ENeumaticoF1::Medio;
	ENeumaticoF1 NeumaticoBoxes = ENeumaticoF1::Duro;
	float Desgaste = 0.f;
	/** Pista mojada (lluvia): cambia el agarre de cada compuesto. */
	bool bPistaMojada = false;
	float ProximoAgarre = 0.f;
	bool bEnZonaBoxes = false;
	bool bEnParada = false;
	float FinParada = 0.f;
	float FinUltimaParada = -1.f;

	// parada interactiva
	bool bParadaInteractiva = false;
	int32 FaseParada = 0;
	int32 RuedaParada = 0;
	float InicioParada = 0.f;
	float InicioMarcador = 0.f;
	float ZonaParadaCentro = 0.5f;
	float InicioRueda = 0.f;          // cuando empezo a cambiarse la rueda actual (-1 = esperando la pulsacion)
	float DuracionRueda = 0.6f;
	TArray<int32> EstadoRuedas;
	TArray<float> ProgresoRuedas;     // 0 = rueda vieja puesta, 1 = rueda nueva puesta
	bool bParadaHechaEnZona = false;
	FVector VelTirones = FVector::ZeroVector;
	FVector AcelTirones = FVector::ZeroVector;
	int32 MarchaTirones = 0;
	float UltimoTiempoParada = 0.f;
	FString ComentarioParada;
	float TiempoComentarioParada = -10.f;
	void ActualizarParadaInteractiva();
	void SiguienteRuedaParada();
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

UCLASS()
class JUEGOCARRERAS_API ACocheF1Cadillac : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Cadillac();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1Alpine : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1Alpine();
};

UCLASS()
class JUEGOCARRERAS_API ACocheF1McLaren : public ACocheF1
{
	GENERATED_BODY()
public:
	ACocheF1McLaren();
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
