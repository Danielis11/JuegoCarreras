#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Escuderias.h"
#include "UI/EstiloUI.h"
#include "MenuPrincipalWidget.generated.h"

class UTextBlock;
class UButton;
class UBorder;
class UCarreraGameInstance;
class AExhibidorCoche;

/**
 * Menu principal en tres pantallas, construido en C++:
 *  01 JUGADORES: 1 jugador o 2 (pantalla dividida); se elige lo primero para que cada uno escoja su coche.
 *  02 MONOPLAZA: el coche en el estudio, ficha del equipo y tarjetas abajo. Con 2 jugadores, ficha de J2
 *                a la derecha: J1 cambia con A/D o el mando 1, J2 con las flechas o el mando 2.
 *  03 CARRERA:   ajustes de la carrera (los elige J1), resumen a la derecha y boton "¡A LA PISTA!".
 * Teclado / mando: A-D cambian de coche (01) o de valor (02), W-S eligen ajuste, Enter avanza, Esc vuelve.
 * Raton: clic en una tarjeta elige el coche; pasar por encima de un ajuste lo selecciona y < > lo cambian.
 */
UCLASS()
class JUEGOCARRERAS_API UMenuPrincipalWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	/** Un ajuste de la carrera: como se cambia, que valor muestra y si esta disponible. */
	struct FFila
	{
		FText Etiqueta;
		TFunction<void(int32)> Cambiar;
		TFunction<FText()> Valor;
		TFunction<bool()> Disponible;
	};

	/** Tarjeta de equipo de la tira inferior. */
	struct FTarjeta
	{
		UButton* Boton = nullptr;
		UBorder* Marco = nullptr;
		UBorder* Fondo = nullptr;
		UBorder* Franja = nullptr;
		Escuderias::FPiezas Emblema;
		UTextBlock* Equipo = nullptr;
		UTextBlock* Modelo = nullptr;
		UTextBlock* Jugador = nullptr;   // "J1", "J2" o "J1 J2" sobre la tarjeta elegida
		float Alzado = 0.f;
	};

	UFUNCTION() void AlClicMenos();
	UFUNCTION() void AlClicMas();
	UFUNCTION() void AlClicTarjeta();
	UFUNCTION() void AlClicAnterior();
	UFUNCTION() void AlClicSiguiente();
	UFUNCTION() void IrACarrera();
	UFUNCTION() void IrAGaraje();
	UFUNCTION() void Correr();
	UFUNCTION() void Salir();
	UFUNCTION() void ElegirUnJugador();
	UFUNCTION() void ElegirDosJugadores();
	void FijarJugadores(int32 N);
	void CambiarCocheJ2(int32 Delta);

	void CrearFilas();
	/** Filas de la pagina activa: [Desde, Hasta). */
	void RangoFilas(int32& Desde, int32& Hasta) const;
	UFUNCTION() void IrAGraficos();
	UWidget* CrearFilaVisual(int32 Indice);
	void CambiarFila(int32 Indice, int32 Delta);
	void CambiarCoche(int32 Delta);
	void Refrescar(bool bCambioCoche);
	void PintarFilas();
	void MostrarPagina(int32 Nueva);
	UCarreraGameInstance* GetGI() const;

	/** Equipo, modelo y color a partir del nombre del coche del catalogo. */
	static void DatosEquipo(const FText& NombreCoche, FString& Equipo, FString& Modelo, FLinearColor& Color);

	TArray<FFila> Filas;
	int32 FilaActiva = 0;
	// portada y pantalla de ajustes
	static constexpr int32 PaginaInicio = 3;
	void AbrirAjustes(int32 Categoria);
	void CerrarAjustes();
	void ActivarInicio(int32 Opcion);
	UFUNCTION() void AlClicInicio();
	TArray<EstiloUI::FElementoMenu> ElementosInicio;
	int32 SelInicio = 0;
	FVector2D Raton0 = FVector2D::ZeroVector;
	UPROPERTY() TObjectPtr<class UAjustesWidget> AjustesMenu;
	UPROPERTY() TObjectPtr<UWidget> PanelInicio;
	UPROPERTY() TObjectPtr<UWidget> AyudaInicio;
	UPROPERTY() TObjectPtr<UWidget> MarcaInicio;
	UPROPERTY() TObjectPtr<UWidget> MarcaCabecera;
	UPROPERTY() TObjectPtr<UWidget> TabsCabecera;
	UPROPERTY() TObjectPtr<UWidget> Cabecera;
	int32 Pagina = 0;
	float InicioPagina = 0.f;
	FVector2D UltimoRaton = FVector2D::ZeroVector;

	// pagina 01: jugadores
	UPROPERTY() TObjectPtr<UWidget> PanelJugadores;
	UPROPERTY() TArray<TObjectPtr<UBorder>> MarcosModo;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TitulosModo;
	UPROPERTY() TObjectPtr<UWidget> AyudaJugadores;

	// ficha del jugador 2 en el garaje
	UPROPERTY() TObjectPtr<UWidget> FichaJ2;
	UPROPERTY() TObjectPtr<UTextBlock> TxtNombreJ2;
	UPROPERTY() TObjectPtr<UTextBlock> TxtSubJ2;
	UPROPERTY() TObjectPtr<UBorder> FranjaJ2;
	Escuderias::FPiezas EmblemaJ2;
	UPROPERTY() TArray<TObjectPtr<UBorder>> SegmentosJ2;
	UPROPERTY() TObjectPtr<UTextBlock> TxtEtiquetaJ1;
	bool bUltimoCambioJ2 = false;
	bool bFocoJ2 = false;

	// pagina 02
	UPROPERTY() TObjectPtr<UWidget> PanelGaraje;
	UPROPERTY() TObjectPtr<UWidget> FichaCoche;
	UPROPERTY() TObjectPtr<UWidget> TiraTarjetas;
	UPROPERTY() TObjectPtr<UBorder> FranjaEquipo;
	Escuderias::FPiezas EmblemaGaraje;
	UPROPERTY() TObjectPtr<UTextBlock> TxtNumeroCoche;
	UPROPERTY() TObjectPtr<UTextBlock> TxtNombreCoche;
	UPROPERTY() TObjectPtr<UTextBlock> TxtSubCoche;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtStats;
	UPROPERTY() TArray<TObjectPtr<UBorder>> Segmentos;   // 3 estadisticas x NumSegmentos
	UPROPERTY() TArray<TObjectPtr<UWidget>> WidgetsTarjetas;
	TArray<FTarjeta> Tarjetas;

	// pagina 03
	UPROPERTY() TObjectPtr<UWidget> PanelCarrera;
	UPROPERTY() TObjectPtr<UWidget> ListaAjustes;
	UPROPERTY() TObjectPtr<UWidget> Resumen;
	UPROPERTY() TArray<TObjectPtr<UBorder>> FondosFila;
	UPROPERTY() TArray<TObjectPtr<UBorder>> AcentosFila;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> EtiquetasFila;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ValoresFila;
	UPROPERTY() TArray<TObjectPtr<UButton>> BotonesMenos;
	UPROPERTY() TArray<TObjectPtr<UButton>> BotonesMas;
	UPROPERTY() TObjectPtr<UBorder> FranjaResumen;
	Escuderias::FPiezas EmblemaResumen;
	UPROPERTY() TObjectPtr<UTextBlock> TxtResumenCoche;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtResumen;
	UPROPERTY() TObjectPtr<UButton> BotonCorrer;

	// cabecera y pie
	UPROPERTY() TArray<TObjectPtr<UBorder>> Pestanas;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtPestanas;
	UPROPERTY() TObjectPtr<UWidget> AyudaGaraje;
	UPROPERTY() TObjectPtr<UWidget> AyudaCarrera;

	static constexpr int32 NumSegmentos = 14;

	TWeakObjectPtr<AExhibidorCoche> Exhibidor;
};
