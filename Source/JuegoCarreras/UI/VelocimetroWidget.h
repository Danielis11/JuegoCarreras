#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"
#include "VelocimetroWidget.generated.h"

/**
 * Velocimetro redondo dibujado a mano (NativePaint): esfera de 0 a 360 km/h con aguja, arco de
 * revoluciones por dentro, marcha y velocidad en el centro, avisos de DRS y limitador de boxes,
 * y abajo el estado de las cuatro ruedas (desgaste y pinchazo).
 */
UCLASS()
class JUEGOCARRERAS_API UVelocimetroWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UVelocimetroWidget(const FObjectInitializer& Inicializador);

protected:
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:
	FSlateBrush Disco;
	FSlateBrush Caja;
	/** Aguja suavizada (km/h) y revoluciones (0-1). */
	float VelocidadMostrada = 0.f;
	float RevolucionesMostradas = 0.f;
};
