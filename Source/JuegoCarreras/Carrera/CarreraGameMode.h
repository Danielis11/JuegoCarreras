#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CarreraGameMode.generated.h"

class ACarreraVehiculo;
class ACarreraCheckpoint;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAlDarSalida);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAlEmpezarCarrera, ACarreraVehiculo*, Vehiculo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAlCompletarVuelta, ACarreraVehiculo*, Vehiculo, int32, Vuelta, float, Tiempo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAlTerminarCarrera, ACarreraVehiculo*, Vehiculo, float, TiempoTotal);

/**
 * Reglas de la carrera: cuenta atras, vueltas, orden de checkpoints y tiempos.
 * Usa el coche, las vueltas y la pintura elegidos en el menu (UCarreraGameInstance).
 */
UCLASS()
class JUEGOCARRERAS_API ACarreraGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ACarreraGameMode();

	virtual void Tick(float DeltaSeconds) override;
	virtual UClass* GetDefaultPawnClassForController_Implementation(AController* InController) override;
	virtual APawn* SpawnDefaultPawnFor_Implementation(AController* NewPlayer, AActor* StartSpot) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera", meta = (ClampMin = "1"))
	int32 NumeroVueltas = 3;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	bool bUsarCuentaAtras = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera", meta = (ClampMin = "0"))
	/** Semaforo estilo F1: se enciende una luz roja por segundo (5) y al apagarse todas, salida. */
	float DuracionCuentaAtras = 5.8f;

	/** Con un F1, el box de parada se coloca en la recta, estos cm antes de la meta. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	float DistanciaBoxesAntesDeMeta = 4500.f;

	UFUNCTION(BlueprintPure, Category = "Carrera")
	int32 GetNumeroCheckpoints() const { return NumeroCheckpoints; }

	/** Segundos que faltan para la salida (0 si ya salio). */
	UFUNCTION(BlueprintPure, Category = "Carrera")
	float GetSegundosParaSalida() const;

	/** Segundos desde la salida (-1 si aun no). */
	UFUNCTION(BlueprintPure, Category = "Carrera")
	float GetSegundosDesdeSalida() const;

	UFUNCTION(BlueprintPure, Category = "Carrera")
	bool HaDadoSalida() const { return bSalidaDada; }

	/** Posicion en carrera (1 = primero) entre los coches de los jugadores. */
	UFUNCTION(BlueprintPure, Category = "Carrera")
	int32 GetPosicion(const ACarreraVehiculo* Vehiculo) const;

	/** Coches de jugadores en la carrera (2 en pantalla dividida). */
	UFUNCTION(BlueprintPure, Category = "Carrera")
	int32 GetNumeroCoches() const;

	/** Linea central del circuito (puntos cada ~5 m, en orden de carrera). Para el minimapa y los bots. */
	const TArray<FVector>& GetTrazado() const { return Trazado; }

	/** Distancia acumulada (cm) de cada punto del trazado. */
	const TArray<float>& GetDistanciasTrazado() const { return DistanciaTrazado; }

	/** Velocidad maxima (cm/s) a la que un bot puede pasar por cada punto del trazado (curvas y frenadas). */
	const TArray<float>& GetVelocidadesTrazado() const { return VelocidadTrazado; }

	float GetMedioAnchoAsfalto() const { return MedioAnchoAsfalto; }

	/** Punto del trazado mas cercano. Con Pista >= 0 solo busca alrededor de ese indice (rapido). */
	int32 PuntoTrazadoCercano(const FVector& Posicion, int32 Pista = -1) const;

	/** Linea central del carril de boxes (de la entrada a la salida). Vacio si el mapa no tiene. */
	const TArray<FVector>& GetCarrilBoxes() const { return CarrilBoxes; }

	/** true si la posicion esta en el carril de boxes (fuera de la pista). */
	bool EstaEnCarrilBoxes(const FVector& Posicion) const;

	/** Velocidad maxima en el carril de boxes (km/h). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	float LimiteBoxesKmh = 80.f;

	/** Agarre lateral (g) y frenada (g) que suponen los bots para calcular su velocidad en curva. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float BotsAgarreG = 2.1f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Bots")
	float BotsFrenadaG = 2.6f;

	/** Distancia (cm) y sentido (-1 izquierda, 1 derecha) de la proxima curva fuerte delante del coche. false si no hay ninguna cerca. */
	bool GetProximaCurva(const ACarreraVehiculo* Vehiculo, float& OutDistancia, int32& OutSentido, float& OutAngulo, int32* OutNumero = nullptr) const;

	/** Coches en carrera ordenados por posicion (1.o primero). */
	void GetClasificacion(TArray<ACarreraVehiculo*>& Out) const;

	/** Metros por la pista hasta la entrada del carril de boxes (-1 si no hay carril). */
	float GetDistanciaEntradaBoxes(const ACarreraVehiculo* Vehiculo) const;

	/** Diferencia con otro coche (el lider): segundos, o vueltas completas en OutVueltas. */
	float GetDiferencia(const ACarreraVehiculo* Vehiculo, const ACarreraVehiculo* Referencia, int32& OutVueltas) const;

	/** Coloca carteles de frenado (150/100/50 m) junto a la pista antes de cada curva fuerte (apagado: avisa el HUD). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	bool bColocarSenalesFrenado = false;  // las alertas de frenada salen en el HUD, no en la pista

	/** Lo llama ACarreraCheckpoint cuando un coche lo cruza. */
	void CheckpointAlcanzado(ACarreraVehiculo* Vehiculo, ACarreraCheckpoint* Checkpoint);

	UPROPERTY(BlueprintAssignable, Category = "Carrera")
	FAlDarSalida AlDarSalida;

	UPROPERTY(BlueprintAssignable, Category = "Carrera")
	FAlEmpezarCarrera AlEmpezarCarrera;

	UPROPERTY(BlueprintAssignable, Category = "Carrera")
	FAlCompletarVuelta AlCompletarVuelta;

	UPROPERTY(BlueprintAssignable, Category = "Carrera")
	FAlTerminarCarrera AlTerminarCarrera;

protected:
	virtual void BeginPlay() override;

private:
	/** Solo en -MedirFPS: apunta en el log contra que choca el coche. */
	UFUNCTION()
	void AlChocarCoche(AActor* Propio, AActor* Otro, FVector Impulso, const FHitResult& Hit);
	double UltimoChoqueLog = 0.0;
	bool bChoquesEnlazados = false;

	void DarSalida();
	void ColocarBoxes();
	void CrearSegundoJugador();
	void CrearBots();
	void CalcularVelocidades();
	/** Casilla k de la parrilla (0 = pole), escalonada a izquierda y derecha cada 8 m. */
	FTransform CasillaParrilla(int32 Casilla) const;
	int32 CasillaJugador(int32 Jugador) const;
	void PrepararTrazado();
	void ColocarSenalesFrenado();

	/** Muro solido entre el carril de boxes y la pista (no se puede atravesar ni cortar por boxes). */
	void CrearMuroBoxes();
	float GetProgreso(const ACarreraVehiculo* Vehiculo) const;
	static int32 IndiceJugador(const AController* Controlador);

	/** Linea central muestreada y, por cada punto, la distancia acumulada (cm). */
	TArray<FVector> Trazado;
	TArray<float> DistanciaTrazado;
	TArray<float> VelocidadTrazado;
	TArray<FVector> CarrilBoxes;
	FBox CajaCarrilBoxes = FBox(ForceInit);
	float LargoVuelta = 0.f;
	float DistanciaMeta = 0.f;
	int32 NumeroBotsCarrera = 0;
	FTransform SalidaParrilla = FTransform::Identity;
	float MedioAnchoAsfalto = 600.f;

	struct FCurva
	{
		int32 Indice = 0;     // punto del trazado donde empieza
		int32 Sentido = 1;    // -1 izquierda, 1 derecha
		float Angulo = 0.f;   // grados que gira en los siguientes 60 m
	};
	TArray<FCurva> Curvas;

	/** Orden en que cruzan la meta final. */
	TArray<TWeakObjectPtr<ACarreraVehiculo>> OrdenLlegada;

	int32 NumeroCheckpoints = 0;
	bool bSalidaDada = false;
	float InicioCuentaAtras = 0.f;
	float TiempoSalida = 0.f;
};
