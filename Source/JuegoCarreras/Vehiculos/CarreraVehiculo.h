#pragma once

#include "CoreMinimal.h"
#include "WheeledVehiclePawn.h"
#include "InputActionValue.h"
#include "CarreraVehiculo.generated.h"

class USpringArmComponent;
class UCameraComponent;
class USpotLightComponent;
class UInputAction;
class UInputMappingContext;
class UMaterialInterface;
class ACicloDia;
struct FInputActionValue;

/**
 * Coche base del juego. Crea un Blueprint hijo (BP_Coche) y asignale una malla
 * esqueletica con huesos de rueda (por ejemplo el SportsCar del Vehicle Feature Pack).
 *
 * Si no asignas acciones de entrada, se crean controles por defecto:
 *   W / Gatillo derecho  = acelerar
 *   S / Gatillo izquierdo = frenar / reversa
 *   A-D / Stick izquierdo = direccion
 *   Espacio / Boton A     = freno de mano
 *   R / Boton Y           = volver al ultimo checkpoint
 *   C / Boton B           = siguiente camara;  X / Cruceta abajo = camara anterior
 *   B (mantener) / Stick izq. = mirar atras
 *   Shift izq. / RB       = subir marcha (cambio manual)
 *   Ctrl izq. / LB        = bajar marcha
 *   M                     = cambio manual / automatico
 *   V                     = mostrar / ocultar el retrovisor
 *   E / Boton X           = DRS (solo F1)
 *   1-2-3 / Cruceta       = neumatico blando / medio / duro para la proxima parada (solo F1)
 */
UCLASS(Abstract)
class JUEGOCARRERAS_API ACarreraVehiculo : public AWheeledVehiclePawn
{
	GENERATED_BODY()

public:
	ACarreraVehiculo();

	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void PawnClientRestart() override;
	virtual void Tick(float DeltaSeconds) override;

	// ---------- Faros, pintura ----------

	UFUNCTION(BlueprintCallable, Category = "Faros")
	void SetFaros(bool bEncendidos);

	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void AplicarPintura(UMaterialInterface* Pintura);

	/** Bloquea/desbloquea el control (cuenta atras). */
	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void SetPuedeConducir(bool bPuede);

	/** Sin fisica ni movimiento: para mostrarlo en el menu. */
	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void PrepararParaExhibicion();

	/** Ranura de material de la carroceria (INDEX_NONE = no se puede pintar). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Carrera")
	int32 IndiceMaterialCarroceria = 2;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	bool bPuedeConducir = true;

	// ---------- Datos para HUD / Blueprints ----------

	UFUNCTION(BlueprintPure, Category = "Carrera")
	float GetVelocidadKmh() const;

	UFUNCTION(BlueprintPure, Category = "Carrera")
	int32 GetMarcha() const;

	UFUNCTION(BlueprintPure, Category = "Carrera")
	float GetTiempoVueltaActual() const;

	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void VolverAlCheckpoint();

	// ---------- Camaras ----------

	/** Vistas: 0 cercana, 1 lejana, 2 helicoptero, 3 cabina, 4 T-cam, 5 morro, 6 ponton, 7 onboard (sobre el casco). */
	static constexpr int32 NumModosCamara = 8;
	/** Vistas quitadas del juego: morro (5) y ponton (6). */
	static bool ModoActivo(int32 Modo) { return Modo != 5 && Modo != 6; }
	/** Numero de vistas que se pueden elegir. */
	static int32 NumModosActivos() { int32 N = 0; for (int32 k = 0; k < NumModosCamara; ++k) { N += ModoActivo(k) ? 1 : 0; } return N; }

	/** Nombre de una vista (para el HUD y el menu). */
	static FText NombreModoCamara(int32 Modo);

	/** Pasa a la siguiente vista (se salta la T-cam si el coche no la tiene). */
	UFUNCTION(BlueprintCallable, Category = "Camara")
	void CambiarCamara();

	UFUNCTION(BlueprintCallable, Category = "Camara")
	void CambiarCamaraAtras();

	UFUNCTION(BlueprintCallable, Category = "Camara")
	void SetModoCamara(int32 Modo);

	UFUNCTION(BlueprintPure, Category = "Camara")
	int32 GetModoCamara() const { return ModoCamara; }

	/** Mientras se mantiene, la camara mira hacia atras. */
	UFUNCTION(BlueprintCallable, Category = "Camara")
	void SetMirandoAtras(bool bAtras) { bMirandoAtras = bAtras; }

	UFUNCTION(BlueprintPure, Category = "Camara")
	FText GetNombreCamara() const;

	// ---------- Caja de cambios ----------

	UFUNCTION(BlueprintCallable, Category = "Cambios")
	void SubirMarcha();

	/** Baja una marcha; no la baja si el motor se pasaria de vueltas. */
	UFUNCTION(BlueprintCallable, Category = "Cambios")
	void BajarMarcha();

	UFUNCTION(BlueprintCallable, Category = "Cambios")
	void SetCambioManual(bool bManual);

	UFUNCTION(BlueprintPure, Category = "Cambios")
	bool IsCambioManual() const { return bCambioManual; }

	/** Revoluciones relativas (0-1) del motor: para la luz de cambio del HUD. */
	UFUNCTION(BlueprintPure, Category = "Cambios")
	float GetFraccionRPM() const;

	// ---------- Retrovisor (camara trasera que se ve arriba en el HUD) ----------

	class UTextureRenderTarget2D* GetRetrovisor() const { return TexturaRetrovisor; }

	UFUNCTION(BlueprintPure, Category = "Retrovisor")
	bool IsRetrovisorVisible() const { return TexturaRetrovisor && bRetrovisorVisible; }

	UFUNCTION(BlueprintCallable, Category = "Retrovisor")
	void AlternarRetrovisor();

	// ---------- Estado de la carrera (lo actualiza el GameMode) ----------

	/** 0 = aun no cruza la salida. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	int32 VueltaActual = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	int32 SiguienteCheckpoint = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	float TiempoInicioVuelta = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	float MejorVuelta = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	TArray<float> TiemposVuelta;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	bool bCarreraTerminada = false;
	/** Vuelta de honor tras la meta: el GameMode conduce el coche y se ignoran los mandos. */
	bool bVueltaHonor = false;
	void ConducirAutomatico(float Gas, float Freno, float Direccion);

	/** Repeticion: la fisica esta congelada y el coche lo mueve AReproductorCarrera. */
	bool bEnRepeticion = false;
	float KmhRepeticion = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	FTransform UltimoCheckpoint;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	bool bTieneCheckpoint = false;

	// Entrada desde fuera (el J1 reenvia las flechas del teclado al coche del J2 en pantalla dividida)
	/** Limitador (km/h, 0 = sin limite): por encima de esta velocidad no acelera. Lo usa el carril de boxes. */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Carrera")
	float LimiteVelocidadKmh = 0.f;

	/** Coche de la IA: sin sombras de faros (rendimiento) y sin entrada de teclado. */
	void ConfigurarComoBot();

	UFUNCTION(BlueprintPure, Category = "Carrera")
	bool EsBot() const { return bEsBot; }

	/** Abreviatura del piloto en la torre de posiciones (los jugadores salen como TU / J1 / J2). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	FString NombrePiloto;
	/** Piloto del campeonato que lleva este coche (indice en UCarreraGameInstance::Pilotos; -1 fuera del campeonato). */
	int32 IndicePiloto = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	int32 Dorsal = 0;

	/** Color del equipo / casco (franja de la torre de posiciones). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Carrera")
	FLinearColor ColorEquipo = FLinearColor(1.f, 0.45f, 0.05f);

	void EntradaAcelerar(float Valor) { Acelerar(FInputActionValue(Valor)); }
	void EntradaFrenar(float Valor) { Frenar(FInputActionValue(Valor)); }
	void EntradaDireccion(float Valor) { Direccion(FInputActionValue(Valor)); }
	void EntradaFrenoMano(bool bPulsado) { bPulsado ? FrenoManoPulsado(FInputActionValue(true)) : FrenoManoSoltado(FInputActionValue(false)); }
	void EntradaDRS() { AlternarDRS(); }
	void EntradaNeumatico(int32 Tipo) { ElegirNeumatico(Tipo); }
	void EntradaSubirMarcha() { SubirMarcha(); }
	void EntradaBajarMarcha() { BajarMarcha(); }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camara")
	TObjectPtr<USpringArmComponent> BrazoCamara;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camara")
	TObjectPtr<UCameraComponent> Camara;

	/** Camara pegada al coche (cabina / T-cam). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Camara")
	TObjectPtr<UCameraComponent> CamaraInterior;

	/** Ojos del piloto (cm, relativos al coche). Cero = encima del techo, calculado con el tamano de la malla. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	FVector PosicionCabina = FVector::ZeroVector;

	/** Camara sobre la toma de aire, como en la tele. Cero = el coche no tiene T-cam. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	FVector PosicionTCam = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float CampoVisionInterior = 92.f;

	int32 ModoCamara = 0;

	/** Casco del piloto (lo crean los coches con cabina); se oculta en la vista de cabina. */
	UPROPERTY() TObjectPtr<class UPrimitiveComponent> CascoPiloto;
	UPROPERTY() TObjectPtr<class UPrimitiveComponent> ViseraPiloto;

	/** Largo del brazo de la camara de persecucion: cerca (modo 0) y lejos (modo 1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float BrazoCerca = 460.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float BrazoLejos = 680.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float AlturaCerca = 105.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float AlturaLejos = 150.f;

	/** Vista helicoptero: alta y lejana, para ver la pista que viene. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float BrazoAlto = 1100.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float AlturaAlta = 420.f;

	bool bMirandoAtras = false;
	float PitchInterior = 0.f;
	float PitchBrazo = -8.f;

	/** Grados de campo de vision que se anaden a 300 km/h en las camaras de persecucion (sensacion de velocidad). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float CampoVisionExtra = 10.f;

	/** La camara de persecucion mira hacia dentro de la curva (grados maximos). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float GiroCamaraEnCurva = 7.f;

	/** Camara de cabina: cuanto se mueve la cabeza con las fuerzas g (cm por g). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camara")
	float CabezaPorG = 1.6f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Retrovisor")
	TObjectPtr<class USceneCaptureComponent2D> Retrovisor;

	UPROPERTY(Transient)
	TObjectPtr<class UTextureRenderTarget2D> TexturaRetrovisor;

	bool bRetrovisorVisible = true;
	bool bCambioManual = false;

	bool bEsBot = false;

	// Acciones especiales de algunos coches (el F1 las implementa)
	virtual void AlternarDRS() {}
	void AplicarPedales();
	/** Control de traccion suave (0-1): multiplica el acelerador; lo ajusta cada coche segun patinen sus ruedas. */
	float FactorTraccion = 1.f;

	/** Campo de vision anadido por efectos (p. ej. DRS abierto); se aplica suavizado. */
	float ExtraCampoVision = 0.f;
	virtual void ElegirNeumatico(int32 Tipo) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Faros")
	TObjectPtr<USpotLightComponent> FaroIzquierdo;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Faros")
	TObjectPtr<USpotLightComponent> FaroDerecho;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Faros")
	float IntensidadFaros = 25000.f;

	// ---------- Entrada (opcional: si se dejan vacias se crean por codigo) ----------

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputMappingContext> ContextoEntrada;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionAcelerar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionFrenar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionDireccion;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionFrenoMano;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionReiniciar;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionCamara;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionDRS;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionNeumaticoBlando;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionNeumaticoMedio;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionNeumaticoDuro;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionNeumaticoIntermedio;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionNeumaticoLluvia;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionSubirMarcha;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionBajarMarcha;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionCambioManual;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionRetrovisor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionCamaraAtras;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Entrada")
	TObjectPtr<UInputAction> AccionMirarAtras;

protected:
	/** Menos giro del volante cuanto mas rapido va el coche. */
	static void ConfigurarDireccionSegunVelocidad(class UChaosWheeledVehicleMovementComponent* Mov);

private:
	void CrearEntradaPorDefecto();

	bool bFarosEncendidos = false;
	float ProximaRevisionCiclo = 0.f;
	TWeakObjectPtr<ACicloDia> CicloDia;

	void Acelerar(const FInputActionValue& Valor);
	void Frenar(const FInputActionValue& Valor);
	void Direccion(const FInputActionValue& Valor);
	void FrenoManoPulsado(const FInputActionValue& Valor);
	void FrenoManoSoltado(const FInputActionValue& Valor);
	void Reiniciar(const FInputActionValue& Valor);
	void PulsarCamara(const FInputActionValue& Valor) { CambiarCamara(); }
	void PulsarDRS(const FInputActionValue& Valor) { AlternarDRS(); }
	void PulsarBlando(const FInputActionValue& Valor) { ElegirNeumatico(0); }
	void PulsarMedio(const FInputActionValue& Valor) { ElegirNeumatico(1); }
	void PulsarDuro(const FInputActionValue& Valor) { ElegirNeumatico(2); }
	void PulsarIntermedio(const FInputActionValue& Valor) { ElegirNeumatico(3); }
	void PulsarLluvia(const FInputActionValue& Valor) { ElegirNeumatico(4); }
	void ColocarCamaraInterior();
	void PulsarSubir(const FInputActionValue& Valor) { SubirMarcha(); }
	void PulsarBajar(const FInputActionValue& Valor) { BajarMarcha(); }
	void PulsarCambioManual(const FInputActionValue& Valor) { SetCambioManual(!bCambioManual); }
	void PulsarRetrovisor(const FInputActionValue& Valor) { AlternarRetrovisor(); }
	void PulsarCamaraAtras(const FInputActionValue& Valor) { CambiarCamaraAtras(); }
	void PulsarMirarAtras(const FInputActionValue& Valor) { bMirandoAtras = true; }
	void SoltarMirarAtras(const FInputActionValue& Valor) { bMirandoAtras = false; }
	bool TieneModo(int32 Modo) const { return ModoActivo(Modo) && (Modo != 4 || !PosicionTCam.IsZero()) && (Modo != 7 || !PosicionCabina.IsZero()); }
	void PrepararRetrovisor();
	void ActualizarCamara(float DeltaSeconds);
	void ActualizarCambioManual();

	float EntradaGas = 0.f;
	float EntradaFreno = 0.f;
	float AyudaFreno = 0.f;
	int32 IndiceAyuda = -1;
	int32 IndiceSuelo = -1;
	void ActualizarAyudaFrenada();
	float CampoVisionBase = 0.f;
	FVector CabezaSuavizada = FVector::ZeroVector;
	FVector VelocidadAnterior = FVector::ZeroVector;
	float GuinadaSuave = 0.f;
	bool bCamaraInicialAplicada = false;
	FVector PosicionInteriorBase = FVector::ZeroVector;
	void ActualizarMarchaAtras();
	bool bCorteInyeccion = false;
};
