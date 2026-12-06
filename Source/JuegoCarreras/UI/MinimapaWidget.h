#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "MinimapaWidget.generated.h"

/**
 * Minimapa redondo tipo radar: centrado en el coche propio y girado con el (lo de delante arriba).
 * Dibuja la pista (ACarreraGameMode::GetTrazado), el carril de boxes, la meta y los rivales
 * (bots en blanco, el otro jugador en azul; los que quedan fuera, pegados al borde).
 * Con mas velocidad se aleja para ver mas pista.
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
};
