#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/EstiloUI.h"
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
	void AlPulsarSiguiente();

	UFUNCTION()
	void AlPulsarReiniciar();

	UFUNCTION()
	void AlPulsarMenu();

	// menu de pausa rediseñado + pantalla de ajustes
	UFUNCTION() void AlPulsarAjustes();
	UFUNCTION() void AlPulsarControles();
	void ActualizarPausa(class ACarreraPlayerController* PC, bool bPausa);
	void AbrirAjustesPausa(int32 Categoria);
	void CerrarAjustesPausa();
	UPROPERTY() TObjectPtr<class UAjustesWidget> AjustesPausa;
	UPROPERTY() TObjectPtr<class UCanvasPanel> RaizAjustes;
	UPROPERTY() TObjectPtr<UWidget> ColumnaPausa;
	UPROPERTY() TObjectPtr<UTextBlock> TxtPausaInfo;
	UCanvasPanelSlot* SlotLienzo = nullptr;
	TArray<EstiloUI::FElementoMenu> ElementosPausa;
	int32 SelPausa = 0;
	bool bPausaAntes = false;
	float AparicionPausa = 0.f;
	float EscalaAplicada = 0.f;
	FVector2D TamAplicado = FVector2D::ZeroVector;

	// repeticion con camaras de TV
	UFUNCTION() void AlPulsarRepeticion();
	UFUNCTION() void AlPulsarSalirRepeticion();
	UFUNCTION() void AlPulsarCocheAnterior();
	UFUNCTION() void AlPulsarCocheSiguiente();
	void ActualizarRepeticion(class AReproductorCarrera* Rep);
	UPROPERTY() TObjectPtr<class UCanvasPanel> RaizHUD;
	UPROPERTY() TObjectPtr<UWidget> PanelRepeticion;
	UPROPERTY() TObjectPtr<UWidget> BotonRepeticion;
	UPROPERTY() TObjectPtr<UTextBlock> TxtPlanoRep;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFocoRep;
	UPROPERTY() TObjectPtr<UBorder> PuntoRep;
	UPROPERTY() TObjectPtr<class UCanvasPanelSlot> SlotBarraRep;
	TMap<TObjectPtr<UWidget>, ESlateVisibility> VisibilidadAntesRep;
	bool bEnRepeticionHUD = false;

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
	// tarjeta de neumaticos
	UPROPERTY() TObjectPtr<UBorder> AcentoF1;
	UPROPERTY() TObjectPtr<UBorder> InsigniaComp;
	UPROPERTY() TObjectPtr<UTextBlock> TxtInsignia;
	UPROPERTY() TObjectPtr<UTextBlock> TxtVida;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SegDesgaste;
	UPROPERTY() TArray<TObjectPtr<UBorder>> RuedasMini;     // 0 DI, 1 DD, 2 TI, 3 TD
	UPROPERTY() TArray<TObjectPtr<UBorder>> ChipsBoxes;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtChipsBoxes;
	UPROPERTY() TObjectPtr<UTextBlock> TxtDRSEstado;
	// efecto DRS: rotulo grande y lineas de velocidad
	UPROPERTY() TObjectPtr<UTextBlock> TxtDRSGrande;
	UPROPERTY() TArray<TObjectPtr<UBorder>> LineasVelocidad;
	UPROPERTY() TArray<TObjectPtr<UCanvasPanelSlot>> SlotsLineas;
	TArray<FVector2D> DatosLineas;                         // X = angulo (rad), Y = fase
	float InicioDRS = -10.f;
	float IntensidadDRS = 0.f;
	bool bDRSAntes = false;
	FVector2D TamPantalla = FVector2D(1920.f, 1080.f);
	// lluvia en pantalla: trazos que caen y gotas que se quedan pegadas a la "lente"
	void ActualizarLluvia(float Dt, float Kmh);
	bool bLluviaHUD = false;
	UPROPERTY() TArray<TObjectPtr<UBorder>> TrazosLluvia;
	UPROPERTY() TArray<TObjectPtr<UCanvasPanelSlot>> SlotsTrazos;
	TArray<FVector4> DatosTrazos;                          // x, y (0..1), velocidad, largo
	UPROPERTY() TArray<TObjectPtr<UBorder>> GotasPantalla;
	UPROPERTY() TArray<TObjectPtr<UCanvasPanelSlot>> SlotsGotas;
	TArray<FVector4> DatosGotas;                           // x, y (0..1), edad, vida
	TArray<float> TamGotas;
	// luces de cambio encima del velocimetro
	UPROPERTY() TArray<TObjectPtr<UBorder>> LucesCambio;
	// notificaciones (toasts) a la izquierda
	struct FToast
	{
		UBorder* Caja = nullptr;
		UBorder* Icono = nullptr;
		UTextBlock* TxtIcono = nullptr;
		UTextBlock* Titulo = nullptr;
		UTextBlock* Detalle = nullptr;
		float Inicio = -100.f;
		float Duracion = 0.f;
	};
	TArray<FToast> Toasts;
	UPROPERTY() TArray<TObjectPtr<UWidget>> WidgetsToast;
	void Notificar(const FString& Titulo, const FString& Detalle, const FLinearColor& Color, const FString& Icono, float Duracion = 3.5f);
	void ActualizarToasts();
	bool bAvisoMitad = false;
	// radio del equipo (voz con filtro de radio) y ambiente de lluvia; solo en el HUD del primer jugador
	void RadioEquipo(const TCHAR* Nombre);
	UPROPERTY() TObjectPtr<class UAudioComponent> RadioActual;
	UPROPERTY() TObjectPtr<class UAudioComponent> AudioLluvia;
	bool bRadioUltima = false;
	// banderas: amarilla, safety car y verde
	void ActualizarBanderas(class ACarreraGameMode* GM, ACarreraVehiculo* Yo);
	UPROPERTY() TObjectPtr<UBorder> PanelBandera;
	UPROPERTY() TObjectPtr<UBorder> FranjaBandera;
	UPROPERTY() TObjectPtr<UTextBlock> TxtBandera;
	UPROPERTY() TObjectPtr<UTextBlock> TxtBanderaDetalle;
	UPROPERTY() TObjectPtr<UTextBlock> TxtBanderaInfo;
	UPROPERTY() TObjectPtr<UBorder> InsigniaBandera;
	UPROPERTY() TObjectPtr<UTextBlock> TxtInsigniaBandera;
	UPROPERTY() TObjectPtr<class UHorizontalBox> RayasBandera;
	UPROPERTY() TArray<TObjectPtr<UBorder>> Rayas;
	int32 EstadoSCAntes = 0;
	bool bAmarillaAntes = false;
	bool bRadioLluvia = false;
	bool bRadioFinal = false;
	int32 UltimoModoCamara = 0;
	bool bEstabaEnParada = false;
	bool bAvisoDesgaste = false;
	bool bAvisoPinchazo = false;
	bool bLimitadorAvisado = false;
	bool bParadaHecha = false;   // ya cambio gomas en esta pasada por boxes
	UPROPERTY() TArray<TObjectPtr<UBorder>> LucesSemaforo;

	// Retrovisor (imagen de la camara trasera del coche) y panel de alertas debajo
	UPROPERTY() TObjectPtr<UImage> ImgRetrovisor;
	UPROPERTY() TObjectPtr<UWidget> MarcoRetrovisor;
	UPROPERTY() TObjectPtr<UObject> RetrovisorAsignado;
	UPROPERTY() TObjectPtr<UBorder> PanelAlerta;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> SlotAlerta;
	UPROPERTY() TObjectPtr<class UVerticalBox> PilaAvisos;
	UPROPERTY() TObjectPtr<class USizeBox> HuecoBandera;     // primer puesto de la pila, para las banderas   // banderas, avisos y guia de curva, apilados

	// Guia de curva: flechas (1-3 segun lo cerrada), medidor de frenada y velocidad recomendada
	UPROPERTY() TObjectPtr<UWidget> PanelCurva;
	UPROPERTY() TObjectPtr<UWidget> IconoCurva;
	UPROPERTY() TArray<TObjectPtr<UWidget>> ChevronesCurva;
	UPROPERTY() TArray<TObjectPtr<UBorder>> BarrasChevron;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SegmentosFreno;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCurvaInfo;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCurvaVel;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCurvaEstado;
	float OpacidadCurva = 0.f;
	bool bHUDDividido = false;
	void ActualizarGuiaCurva(class ACarreraGameMode* GM, ACarreraVehiculo* Vehiculo, float Dt);
	UPROPERTY() TObjectPtr<UWidget> ChasisParada;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCambio;

	// Panel interactivo de la parada en boxes
	UPROPERTY() TObjectPtr<UWidget> PanelParada;
	UPROPERTY() TObjectPtr<UTextBlock> TxtParadaCrono;
	UPROPERTY() TObjectPtr<UTextBlock> TxtParadaInstruccion;
	UPROPERTY() TObjectPtr<UTextBlock> TxtParadaComentario;
	UPROPERTY() TObjectPtr<UWidget> FilaCompuestos;
	UPROPERTY() TArray<TObjectPtr<UBorder>> TilesCompuesto;
	UPROPERTY() TObjectPtr<UWidget> FilaRuedas;
	UPROPERTY() TArray<TObjectPtr<UBorder>> TilesRueda;      // por posicion: 0 DI, 1 DD, 2 TI, 3 TD
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtTilesRueda;
	UPROPERTY() TObjectPtr<UWidget> BarraParada;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SegmentosParada;
	// ficha del compuesto elegido (a un lado del panel de la parada)
	UPROPERTY() TObjectPtr<UWidget> FichaNeumatico;
	FString CortaCompuesto;
	UPROPERTY() TObjectPtr<UBorder> PuntoFicha;
	UPROPERTY() TObjectPtr<UImage> ImgFichaRueda;
	float AnguloVolante = 0.f;
	bool bAvisosCompactos = false;
	bool bAlertaCompactaAplicada = false;
	bool bBanderaCompactaAplicada = false;
	UPROPERTY() TObjectPtr<class AVistaNeumatico> VistaNeumatico;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFichaNombre;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFichaTipo;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFichaApto;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFichaDesc;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFichaVida;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtFichaEtiqueta;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtFichaValor;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SegmentosFicha;   // 3 barras x 10
	void ActualizarPanelParada(class ACocheF1* F1);
	float AltoRetrovisor = 0.f;
	bool bAvisoCambio = false;

	// Torre de posiciones (estilo retransmision)
	struct FFilaTorre
	{
		UBorder* Fondo = nullptr;
		UBorder* CajaPos = nullptr;
		UTextBlock* Pos = nullptr;
		UBorder* Franja = nullptr;
		UBorder* EmblemaFondo = nullptr;
		UBorder* EmblemaBanda = nullptr;
		UTextBlock* EmblemaCodigo = nullptr;
		UTextBlock* Dorsal = nullptr;
		UTextBlock* Nombre = nullptr;
		UTextBlock* Diferencia = nullptr;
	};
	TArray<FFilaTorre> FilasTorre;
	UPROPERTY() TArray<TObjectPtr<UWidget>> WidgetsTorre;
	UPROPERTY() TObjectPtr<UWidget> PanelTorre;
	UPROPERTY() TObjectPtr<UTextBlock> TxtCabeceraTorre;
	UPROPERTY() TObjectPtr<UTextBlock> TxtVidaGrande;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFPS;
	int32 FramesFPS = 0;
	float TiempoFPS = 0.f;
	UPROPERTY() TArray<TObjectPtr<UBorder>> AnillosCompuesto;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtCompuestoParada;
	// Cronos por sector y delta en vivo frente a la mejor vuelta
	UPROPERTY() TObjectPtr<UTextBlock> TxtDelta;
	UPROPERTY() TObjectPtr<UBorder> FondoDelta;
	UPROPERTY() TArray<TObjectPtr<UBorder>> CajasSector;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtSectores;
	float SectorMejor[3] = { 0.f, 0.f, 0.f };
	float SectorAnterior[3] = { 0.f, 0.f, 0.f };
	int32 SectorActual = 0;
	float InicioSector = 0.f;
	int32 VueltaSectores = -1;
	static constexpr int32 PuntosPerfil = 200;
	int32 IndicePerfil = -1;
	TArray<float> PerfilActual;
	TArray<float> PerfilMejor;
	void ActualizarSectores(class ACarreraGameMode* GM, ACarreraVehiculo* V);
	void CerrarSector(int32 S, float T);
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

	// Animacion de fin de carrera (victoria, podio o derrota)
	UPROPERTY() TObjectPtr<UWidget> CapaFinal;
	UPROPERTY() TObjectPtr<UBorder> VeloFinal;
	UPROPERTY() TObjectPtr<UBorder> DestelloFinal;
	UPROPERTY() TObjectPtr<UBorder> FranjaFinal;
	UPROPERTY() TObjectPtr<UCanvasPanelSlot> SlotFranjaFinal;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFinalPos;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFinalTitulo;
	UPROPERTY() TObjectPtr<UTextBlock> TxtFinalSub;
	UPROPERTY() TArray<TObjectPtr<UWidget>> TirasMeta;
	UPROPERTY() TArray<TObjectPtr<UBorder>> Confeti;
	UPROPERTY() TArray<TObjectPtr<UCanvasPanelSlot>> SlotsConfeti;
	struct FPapel { FVector2D Pos; FVector2D Vel; float Rot = 0.f; float VRot = 0.f; float Fase = 0.f; };
	TArray<FPapel> Papeles;
	float InicioFinal = -1.f;
	int32 TipoFinal = 0;
	/** Campeonato: textos de la pantalla final (parrilla tras la clasificacion o puntos tras la carrera). */
	void PrepararFinalCampeonato(class UCarreraGameInstance* GI, int32& InOutPos, int32& InOutCoches);
	UPROPERTY() TObjectPtr<UTextBlock> TxtTituloResultados;
	UPROPERTY() TObjectPtr<UTextBlock> TxtBotonSiguiente;      // 0 victoria, 1 podio, 2 fuera del podio, 3 sin rivales
	bool bResultadosVisibles = false;
	void ActualizarCelebracion(const FGeometry& Geo);

	float FinMensaje = 0.f;
	bool bFinalMostrado = false;
	bool bEnlazado = false;
};
