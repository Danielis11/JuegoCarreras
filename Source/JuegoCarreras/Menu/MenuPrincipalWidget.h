#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MenuPrincipalWidget.generated.h"

class UTextBlock;
class UButton;
class UBorder;
class UCarreraGameInstance;
class AExhibidorCoche;

/**
 * Menu principal estilo arcade de carreras, construido en C++: filas inclinadas con acento de neon,
 * ficha del monoplaza con barras por segmentos, tarjeta de controles y barra de teclas abajo.
 * Teclado / mando: arriba-abajo eligen fila, izquierda-derecha cambian el valor, Enter / A sale a pista.
 * Con el raton: pasar por encima elige la fila; las flechas < > cambian el valor.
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
	/** Una opcion del menu: como se cambia, que valor muestra y si esta disponible. */
	struct FFila
	{
		FText Etiqueta;
		TFunction<void(int32)> Cambiar;
		TFunction<FText()> Valor;
		TFunction<bool()> Disponible;
	};

	UFUNCTION() void AlClicMenos();
	UFUNCTION() void AlClicMas();
	UFUNCTION() void Correr();
	UFUNCTION() void Salir();

	void CrearFilas();
	UWidget* CrearFilaVisual(int32 Indice);
	void CambiarFila(int32 Indice, int32 Delta);
	void Refrescar(bool bCambioCoche);
	void PintarFilas();
	UCarreraGameInstance* GetGI() const;

	TArray<FFila> Filas;
	int32 FilaActiva = 0;
	FVector2D UltimoRaton = FVector2D::ZeroVector;

	UPROPERTY() TArray<TObjectPtr<UBorder>> FondosFila;
	UPROPERTY() TArray<TObjectPtr<UBorder>> AcentosFila;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> EtiquetasFila;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> ValoresFila;
	UPROPERTY() TArray<TObjectPtr<UButton>> BotonesMenos;
	UPROPERTY() TArray<TObjectPtr<UButton>> BotonesMas;

	UPROPERTY() TObjectPtr<UTextBlock> TxtNombreCoche;
	UPROPERTY() TObjectPtr<UTextBlock> TxtSubCoche;
	UPROPERTY() TObjectPtr<UTextBlock> TxtPista;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtStats;
	/** 3 estadisticas x NumSegmentos */
	UPROPERTY() TArray<TObjectPtr<UBorder>> Segmentos;
	UPROPERTY() TObjectPtr<UButton> BotonCorrer;

	static constexpr int32 NumSegmentos = 14;

	TWeakObjectPtr<AExhibidorCoche> Exhibidor;
};
