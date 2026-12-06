#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"

/** Ayudas para construir la interfaz desde C++ con un estilo comun. */
namespace EstiloUI
{
	inline const FLinearColor Naranja(1.f, 0.42f, 0.05f);
	inline const FLinearColor Blanco(1.f, 1.f, 1.f);
	inline const FLinearColor Gris(0.65f, 0.67f, 0.72f);
	inline const FLinearColor Panel(0.02f, 0.025f, 0.035f, 0.82f);

	inline FSlateFontInfo Fuente(int32 Tamano, bool bNegrita = true)
	{
		return FCoreStyle::GetDefaultFontStyle(bNegrita ? "Bold" : "Regular", Tamano);
	}

	inline UTextBlock* Texto(UWidgetTree* Arbol, const FText& Contenido, int32 Tamano, const FLinearColor& Color = Blanco, bool bNegrita = true)
	{
		UTextBlock* T = Arbol->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(Contenido);
		T->SetFont(Fuente(Tamano, bNegrita));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetShadowOffset(FVector2D(2.f, 2.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.6f));
		return T;
	}

	inline FButtonStyle EstiloBoton(const FLinearColor& Base, const FLinearColor& Encima)
	{
		FButtonStyle S;
		S.SetNormal(FSlateRoundedBoxBrush(Base, 8.f));
		S.SetHovered(FSlateRoundedBoxBrush(Encima, 8.f));
		S.SetPressed(FSlateRoundedBoxBrush(Encima * 0.75f, 8.f));
		S.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.2f, 0.2f, 0.2f, 0.5f), 8.f));
		S.SetNormalPadding(FMargin(18.f, 10.f));
		S.SetPressedPadding(FMargin(18.f, 12.f, 18.f, 8.f));
		return S;
	}

	/** Boton con texto. Principal = naranja; si no, gris oscuro que se ilumina al pasar el raton. */
	inline UButton* Boton(UWidgetTree* Arbol, const FText& Contenido, int32 Tamano, bool bPrincipal = false, UTextBlock** OutTexto = nullptr)
	{
		UButton* B = Arbol->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetStyle(bPrincipal
			? EstiloBoton(Naranja, FLinearColor(1.f, 0.6f, 0.2f))
			: EstiloBoton(FLinearColor(0.12f, 0.13f, 0.16f, 0.95f), FLinearColor(0.85f, 0.35f, 0.05f)));
		UTextBlock* T = Texto(Arbol, Contenido, Tamano);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		if (OutTexto)
		{
			*OutTexto = T;
		}
		return B;
	}

	inline UBorder* Fondo(UWidgetTree* Arbol, const FLinearColor& Color = Panel, float Radio = 14.f, const FMargin& Relleno = FMargin(28.f))
	{
		UBorder* B = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrush(FSlateRoundedBoxBrush(Color, Radio));
		B->SetPadding(Relleno);
		return B;
	}

	inline UProgressBar* Barra(UWidgetTree* Arbol, const FLinearColor& Color = Naranja)
	{
		UProgressBar* P = Arbol->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
		P->SetFillColorAndOpacity(Color);
		P->SetPercent(0.f);
		return P;
	}

	inline FText FormatearTiempo(float Segundos)
	{
		if (Segundos <= 0.f)
		{
			return FText::FromString(TEXT("0:00.000"));
		}
		const int32 Minutos = FMath::FloorToInt(Segundos / 60.f);
		const float Resto = Segundos - Minutos * 60.f;
		return FText::FromString(FString::Printf(TEXT("%d:%06.3f"), Minutos, Resto));
	}
}
