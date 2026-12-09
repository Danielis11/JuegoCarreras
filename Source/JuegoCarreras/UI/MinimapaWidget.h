#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "MinimapaWidget.generated.h"

/**
 * Mapa del circuito entero, flotando sin fondo: trazado como una linea clara fina con sombra, carril de
 * boxes punteado, meta, y cada coche como un punto del color de su escuderia. El propio va mas grande,
 * con aro blanco y un pulso. El circuito se gira una vez para que ocupe el maximo del recuadro.
 */
UCLASS()
class JUEGOCARRERAS_API UMinimapaWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UMinimapaWidget(const FObjectInitializer& Inicializador);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:
	FSlateBrush Disco;
	/** Trazado ya proyectado (girado, en 0..1) y la transformacion mundo -> mapa. */
	mutable TArray<FVector2D> Linea;
	mutable TArray<FVector2D> Boxes;
	/** Sector (0..2) de cada punto de Linea y si esta en zona de DRS (recta larga). */
	mutable TArray<uint8> SectorPunto;
	mutable TArray<bool> DrsPunto;
	mutable int32 PuntosCacheados = -1;
	mutable float Coseno = 1.f, Seno = 0.f, EscalaMapa = 1.f;
	mutable FVector2D Minimo = FVector2D::ZeroVector, Desfase = FVector2D::ZeroVector;
	void Preparar(const class ACarreraGameMode* GM, const FVector2D& Tam) const;
	FVector2D AMapa(const FVector& P) const;
};
