#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "HUDCarreraWidget.generated.h"

class UTextBlock;
class UProgressBar;
class UWidget;
class UBorder;
class UImage;
class UCanvasPanelSlot;
class ACarreraVehiculo;

/**
 * HUD de la carrera, construido en C++: vuelta, tiempos, velocimetro, marcha,
 * cuenta atras, mensajes, menu de pausa y pantalla final.
 */
UCLASS()
class JUEGOCARRERAS_API UHUDCarreraWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void MostrarMensaje(const FText& Mensaje, float Duracion = 2.f);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	UFUNCTION()
	void AlCompletarVuelta(ACarreraVehiculo* Vehiculo, int32 Vuelta, float Tiempo);

	UFUNCTION()
	void AlPulsarContinuar();

	UFUNCTION()
	void AlPulsarReiniciar();

	UFUNCTION()
	void AlPulsarMenu();

	void MostrarFinal(ACarreraVehiculo* Vehiculo);

	UPROPERTY() TObjectPtr<UTextBlock> TxtVuelta;
	UPROPERTY() TObjectPtr<UTextBlock> TxtPosicion;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCurva;
	UPROPERTY() TObjectPtr<UWidget> Minimapa;
	UPROPERTY() TObjectPtr<UTextBlock> TxtTiempo;
	UPROPERTY() TObjectPtr<UTextBlock> TxtMejor;
	UPROPERTY() TObjectPtr<UTextBlock> TxtReloj;
	UPROPERTY() TObjectPtr<UTextBlock> TxtVelocidad;
	UPROPERTY() TObjectPtr<UTextBlock> TxtMarcha;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCentro;
	UPROPERTY() TObjectPtr<UTextBlock> TxtMensaje;
	UPROPERTY() TObjectPtr<UTextBlock> TxtResultados;
	UPROPERTY() TObjectPtr<UWidget> PanelPausa;
	UPROPERTY() TObjectPtr<UWidget> PanelFinal;
	UPROPERTY() TObjectPtr<UWidget> PanelSemaforo;
	UPROPERTY() TObjectPtr<UWidget> PanelF1;
	UPROPERTY() TObjectPtr<UTextBlock> TxtNeumatico;
	UPROPERTY() TObjectPtr<UTextBlock> TxtDesgaste;
	UPROPERTY() TObjectPtr<UTextBlock> TxtBoxes;
	UPROPERTY() TObjectPtr<UBorder> FondoDRS;
	UPROPERTY() TObjectPtr<UTextBlock> TxtDRS;
	int32 UltimoModoCamara = 0;
	bool bEstabaEnParada = false;
	bool bAvisoDesgaste = false;
	bool bAvisoPinchazo = false;
	bool bLimitadorAvisado = false;
	UPROPERTY() TArray<TObjectPtr<UBorder>> LucesSemaforo;

	// Retrovisor (imagen de la camara trasera del coche) y panel de alertas debajo
	UPROPERTY() TObjectPtr<UImage> ImgRetrovisor;
	UPROPERTY() TObjectPtr<UWidget> MarcoRetrovisor;
	UPROPERTY() TObjectPtr<UObject> RetrovisorAsignado;
	UPROPERTY() TObjectPtr<UBorder> PanelAlerta;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> SlotAlerta;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCambio;
	float AltoRetrovisor = 0.f;
	bool bAvisoCambio = false;

	// Torre de posiciones (estilo retransmision)
	struct FFilaTorre
	{
		UBorder* Fondo = nullptr;
		UBorder* CajaPos = nullptr;
		UTextBlock* Pos = nullptr;
		UBorder* Franja = nullptr;
		UTextBlock* Dorsal = nullptr;
		UTextBlock* Nombre = nullptr;
		UTextBlock* Diferencia = nullptr;
	};
	TArray<FFilaTorre> FilasTorre;
	UPROPERTY() TArray<TObjectPtr<UWidget>> WidgetsTorre;
	UPROPERTY() TObjectPtr<UWidget> PanelTorre;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCabeceraTorre;
	float SiguienteTorre = 0.f;
	int32 FilasMaxTorre = 10;
	void ActualizarTorre(class ACarreraGameMode* GM, ACarreraVehiculo* Yo);

	// Tablero de a bordo (vistas interiores): LEDs de RPM, pedales, velocidad, marcha, posicion y curva
	UPROPERTY() TObjectPtr<UWidget> PanelABordo;
	UPROPERTY() TObjectPtr<UWidget> Velocimetro;
	UPROPERTY() TArray<TObjectPtr<UBorder>> LedsRPM;
	UPROPERTY() TObjectPtr<UProgressBar> BarraGas;
	UPROPERTY() TObjectPtr<UProgressBar> BarraFreno;
	UPROPERTY() TObjectPtr<UTextBlock> TxtABVelocidad;
	UPROPERTY() TObjectPtr<UTextBlock> TxtABMarcha;
	UPROPERTY() TObjectPtr<UTextBlock> TxtABPosicion;
	UPROPERTY() TObjectPtr<UTextBlock> TxtABCurva;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtMarchas;

	float FinMensaje = 0.f;
	bool bFinalMostrado = false;
	bool bEnlazado = false;
};
