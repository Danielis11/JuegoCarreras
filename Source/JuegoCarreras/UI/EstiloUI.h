#pragma once

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"

/** Ayudas para construir la interfaz desde C++ con un estilo comun. */
namespace EstiloUI
{
	inline const FLinearColor Naranja(1.f, 0.42f, 0.05f);
	inline const FLinearColor Blanco(1.f, 1.f, 1.f);
	inline const FLinearColor Gris(0.65f, 0.67f, 0.72f);
	inline const FLinearColor Panel(0.02f, 0.025f, 0.035f, 0.82f);

	/** Familia de letra del juego: Roboto condensada (negrita), Black Italic para cifras grandes y Medium para
	 *  textos normales. Los .ttf van en Content/JuegoCarreras/UI/Fuentes (se empaquetan como archivos sueltos);
	 *  si faltan, se usa la letra por defecto. */
	inline TSharedPtr<const FCompositeFont> FamiliaCarrera()
	{
		static TSharedPtr<const FCompositeFont> Familia = []() -> TSharedPtr<const FCompositeFont>
		{
			const FString Dir = FPaths::ProjectContentDir() / TEXT("JuegoCarreras/UI/Fuentes/");
			const TPair<const TCHAR*, const TCHAR*> Caras[] = {
				{ TEXT("Bold"), TEXT("Roboto-BoldCondensed.ttf") },
				{ TEXT("BoldItalic"), TEXT("Roboto-BoldCondensedItalic.ttf") },
				{ TEXT("Black"), TEXT("Roboto-BlackItalic.ttf") },
				{ TEXT("Regular"), TEXT("Roboto-Medium.ttf") } };
			for (const auto& C : Caras)
			{
				if (!FPaths::FileExists(Dir + C.Value))
				{
					return nullptr;
				}
			}
			TSharedRef<FStandaloneCompositeFont> F = MakeShared<FStandaloneCompositeFont>();
			for (const auto& C : Caras)
			{
				F->DefaultTypeface.AppendFont(C.Key, Dir + C.Value, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			}
			// caracteres que no tenga Roboto (flechas, simbolos): los de la letra del motor
			const FString Motor = FPaths::EngineContentDir() / TEXT("Slate/Fonts/DroidSansFallback.ttf");
			if (FPaths::FileExists(Motor))
			{
				F->FallbackTypeface.Typeface.AppendFont(TEXT("Regular"), Motor, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
			}
			return F;
		}();
		return Familia;
	}

	inline FSlateFontInfo Fuente(int32 Tamano, bool bNegrita = true)
	{
		if (TSharedPtr<const FCompositeFont> F = FamiliaCarrera())
		{
			return FSlateFontInfo(F, Tamano, bNegrita ? TEXT("Bold") : TEXT("Regular"));
		}
		return FCoreStyle::GetDefaultFontStyle(bNegrita ? "Bold" : "Regular", Tamano);
	}

	/** Cifras grandes (velocidad, marcha, posicion): Black Italic. */
	inline FSlateFontInfo FuenteCifras(int32 Tamano)
	{
		if (TSharedPtr<const FCompositeFont> F = FamiliaCarrera())
		{
			return FSlateFontInfo(F, Tamano, TEXT("Black"));
		}
		return FCoreStyle::GetDefaultFontStyle("BoldItalic", Tamano);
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

	// ---- Estilo del menu principal (tarjetas oscuras redondeadas con acento cian), para que todas las
	// pantallas (pausa, resultados...) se vean de la misma familia.
	inline const FLinearColor Cian(0.f, 0.78f, 1.f);
	inline const FLinearColor TarjetaColor(0.03f, 0.035f, 0.05f, 0.94f);

	// ---- Paneles flotantes de carrera: "cristal" azul noche translucido con un filo claro de 1 px.
	// El relleno del pincel es blanco: el color se da con SetBrushColor (asi se puede teñir al avisar).
	inline const FLinearColor Cristal(0.016f, 0.022f, 0.034f, 0.74f);
	inline FSlateBrush PincelCristal(float Radio = 12.f)
	{
		return FSlateRoundedBoxBrush(FLinearColor::White, Radio, FLinearColor(0.75f, 0.85f, 1.f, 0.16f), 1.f);
	}

	/** Boton secundario del menu: oscuro, se ilumina en cian al pasar el raton. */
	inline UButton* BotonMenu(UWidgetTree* Arbol, const FText& Contenido, int32 Tamano)
	{
		UButton* B = Arbol->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetStyle(EstiloBoton(FLinearColor(0.07f, 0.08f, 0.11f, 0.96f), FLinearColor(0.f, 0.36f, 0.52f, 0.96f)));
		UTextBlock* T = Texto(Arbol, Contenido, Tamano);
		T->SetJustification(ETextJustify::Center);
		B->AddChild(T);
		return B;
	}

	/**
	 * Tarjeta como las del menu: fondo oscuro redondeado, linea de acento arriba, etiqueta pequena en cian
	 * ("GRAN PREMIO  ·  ...") y titulo grande en blanco. Devuelve la tarjeta y deja en OutContenido la caja
	 * vertical donde anadir el resto.
	 */
	inline UWidget* TarjetaMenu(UWidgetTree* Arbol, const FString& Etiqueta, const FString& Titulo, float Ancho,
		UVerticalBox*& OutContenido, UTextBlock** OutTitulo = nullptr, UBorder** OutAcento = nullptr)
	{
		UBorder* Fondo = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		Fondo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 16.f));
		Fondo->SetBrushColor(TarjetaColor);
		Fondo->SetPadding(FMargin(0.f));
		UVerticalBox* V = Arbol->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Fondo->SetContent(V);
		// linea de acento
		UBorder* Acento = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		Acento->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
		Acento->SetBrushColor(Cian);
		USizeBox* SA = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SA->SetHeightOverride(4.f);
		SA->SetContent(Acento);
		UVerticalBoxSlot* S0 = V->AddChildToVerticalBox(SA);
		S0->SetPadding(FMargin(26.f, 0.f, 26.f, 0.f));
		// cabecera
		UVerticalBox* Cuerpo = Arbol->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UVerticalBoxSlot* S1 = V->AddChildToVerticalBox(Cuerpo);
		S1->SetPadding(FMargin(34.f, 22.f, 34.f, 30.f));
		UTextBlock* TEt = Texto(Arbol, FText::FromString(Etiqueta), 14, Cian);
		Cuerpo->AddChildToVerticalBox(TEt);
		UTextBlock* TTi = Texto(Arbol, FText::FromString(Titulo), 46, Blanco);
		UVerticalBoxSlot* S2 = Cuerpo->AddChildToVerticalBox(TTi);
		S2->SetPadding(FMargin(0.f, 0.f, 0.f, 18.f));
		OutContenido = Cuerpo;
		if (OutTitulo) { *OutTitulo = TTi; }
		if (OutAcento) { *OutAcento = Acento; }
		USizeBox* Caja = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Caja->SetMinDesiredWidth(Ancho);
		Caja->SetContent(Fondo);
		return Caja;
	}


	// ---- Estilo "parrilla" (menus rediseñados: ajustes, pausa, menu principal): casi negro, acento rojo carrera,
	// la seleccion en blanco con texto oscuro y titulos en cursiva gruesa.
	inline const FLinearColor RojoCarrera(1.f, 0.16f, 0.11f);
	inline const FLinearColor FondoNegro(0.008f, 0.01f, 0.016f, 0.94f);
	inline const FLinearColor PlacaMenu(0.035f, 0.04f, 0.055f, 0.96f);
	inline const FLinearColor TextoOscuro(0.02f, 0.025f, 0.04f);
	inline const FLinearColor GrisClaro(0.78f, 0.8f, 0.85f);

	/** Boton plano del estilo parrilla: placa oscura que se vuelve roja al pasar el raton. */
	inline UButton* BotonParrilla(UWidgetTree* Arbol, const FText& Contenido, int32 Tamano, bool bPrincipal = false, UTextBlock** OutTexto = nullptr)
	{
		UButton* B = Arbol->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle S;
		const FLinearColor Base = bPrincipal ? RojoCarrera : FLinearColor(0.07f, 0.075f, 0.1f, 0.96f);
		const FLinearColor Encima = bPrincipal ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.75f, 0.12f, 0.08f, 0.98f);
		S.SetNormal(FSlateRoundedBoxBrush(Base, 4.f));
		S.SetHovered(FSlateRoundedBoxBrush(Encima, 4.f));
		S.SetPressed(FSlateRoundedBoxBrush(Encima * 0.8f, 4.f));
		S.SetNormalPadding(FMargin(18.f, 8.f));
		S.SetPressedPadding(FMargin(18.f, 10.f, 18.f, 6.f));
		B->SetStyle(S);
		UTextBlock* T = Texto(Arbol, Contenido, Tamano);
		T->SetFont(FuenteCifras(Tamano));
		T->SetJustification(ETextJustify::Center);
		T->SetShadowColorAndOpacity(FLinearColor::Transparent);
		B->AddChild(T);
		if (OutTexto) { *OutTexto = T; }
		return B;
	}

	/** Entrada grande de un menu vertical (portada, pausa): [marca] 01  TITULO / subtitulo. */
	struct FElementoMenu
	{
		UButton* Boton = nullptr;
		UBorder* Fondo = nullptr;
		UBorder* Marca = nullptr;
		UTextBlock* Numero = nullptr;
		UTextBlock* Titulo = nullptr;
		UTextBlock* Sub = nullptr;
		float Brillo = 0.f;
	};

	inline FElementoMenu ElementoMenu(UWidgetTree* Arbol, int32 Indice, const FString& Titulo, const FString& Sub, float Ancho, int32 TamTitulo = 26)
	{
		FElementoMenu E;
		E.Boton = Arbol->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle S;
		S.SetNormal(FSlateNoResource());
		S.SetHovered(FSlateNoResource());
		S.SetPressed(FSlateNoResource());
		S.SetNormalPadding(FMargin(0.f));
		S.SetPressedPadding(FMargin(0.f));
		E.Boton->SetStyle(S);
		E.Fondo = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		E.Fondo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
		E.Fondo->SetBrushColor(FLinearColor::Transparent);
		E.Fondo->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
		UHorizontalBox* H = Arbol->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		E.Fondo->SetContent(H);
		E.Marca = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		E.Marca->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 1.f));
		E.Marca->SetBrushColor(FLinearColor::Transparent);
		USizeBox* SM = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SM->SetWidthOverride(6.f);
		SM->SetContent(E.Marca);
		UHorizontalBoxSlot* HM = H->AddChildToHorizontalBox(SM);
		HM->SetVerticalAlignment(VAlign_Fill);
		E.Numero = Texto(Arbol, FText::FromString(FString::Printf(TEXT("%02d"), Indice)), 15, RojoCarrera);
		E.Numero->SetFont(FuenteCifras(15));
		E.Numero->SetShadowColorAndOpacity(FLinearColor::Transparent);
		UHorizontalBoxSlot* HN = H->AddChildToHorizontalBox(E.Numero);
		HN->SetPadding(FMargin(16.f, 0.f, 14.f, 0.f));
		HN->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* V = Arbol->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		E.Titulo = Texto(Arbol, FText::FromString(Titulo), TamTitulo, Blanco);
		E.Titulo->SetFont(FuenteCifras(TamTitulo));
		E.Titulo->SetShadowColorAndOpacity(FLinearColor::Transparent);
		V->AddChildToVerticalBox(E.Titulo);
		E.Sub = Texto(Arbol, FText::FromString(Sub), 12, Gris, false);
		E.Sub->SetShadowColorAndOpacity(FLinearColor::Transparent);
		V->AddChildToVerticalBox(E.Sub);
		UHorizontalBoxSlot* HV = H->AddChildToHorizontalBox(V);
		HV->SetVerticalAlignment(VAlign_Center);
		HV->SetPadding(FMargin(0.f, 8.f, 0.f, 8.f));
		USizeBox* Caja = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Caja->SetWidthOverride(Ancho);
		Caja->SetContent(E.Fondo);
		E.Boton->AddChild(Caja);
		return E;
	}

	/** Pinta una entrada: la elegida es una placa blanca con texto oscuro; las demas, texto sobre el fondo. */
	inline void PintarElementoMenu(FElementoMenu& E, bool bSel, float Dt, bool bActivo = true)
	{
		E.Brillo = FMath::FInterpTo(E.Brillo, bSel ? 1.f : (E.Boton->IsHovered() ? 0.35f : 0.f), FMath::Min(Dt, 0.05f), 14.f);
		const float B = E.Brillo;
		E.Fondo->SetBrushColor(FLinearColor(0.93f, 0.94f, 0.97f, B * 0.97f));
		E.Marca->SetBrushColor(FLinearColor(RojoCarrera.R, RojoCarrera.G, RojoCarrera.B, B));
		const float A = bActivo ? 1.f : 0.4f;
		E.Titulo->SetColorAndOpacity(FSlateColor(FMath::Lerp(FLinearColor(0.92f, 0.93f, 0.96f, A), FLinearColor(TextoOscuro.R, TextoOscuro.G, TextoOscuro.B, A), B)));
		E.Sub->SetColorAndOpacity(FSlateColor(FMath::Lerp(FLinearColor(0.6f, 0.62f, 0.68f, A), FLinearColor(0.25f, 0.27f, 0.32f, A), B)));
		E.Fondo->SetRenderTranslation(FVector2D(10.f * B, 0.f));
	}
}
