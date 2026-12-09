#pragma once

// Identidad visual de cada escuderia: codigo de tres letras y sus dos colores representativos, y un
// emblema propio (no son los logotipos oficiales, que son marcas registradas): placa redondeada del
// color principal, banda diagonal del secundario y el codigo encima.

#include "CoreMinimal.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Styling/SlateBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"

struct FEscuderia
{
	const TCHAR* Codigo;
	FLinearColor Principal;
	FLinearColor Secundario;
};

namespace Escuderias
{
	/** Busca por nombre del coche ("F1 Ferrari SF-26") o de su clase ("CocheF1Ferrari"). */
	inline const FEscuderia& De(const FString& Nombre)
	{
		static const FEscuderia Ferrari  { TEXT("FER"), FLinearColor(0.86f, 0.04f, 0.04f), FLinearColor(1.f, 0.84f, 0.05f) };
		static const FEscuderia RedBull  { TEXT("RBR"), FLinearColor(0.04f, 0.07f, 0.3f),  FLinearColor(0.95f, 0.12f, 0.15f) };
		static const FEscuderia Mercedes { TEXT("MER"), FLinearColor(0.1f, 0.1f, 0.11f),   FLinearColor(0.f, 0.85f, 0.75f) };
		static const FEscuderia Aston    { TEXT("AMR"), FLinearColor(0.f, 0.36f, 0.27f),   FLinearColor(0.78f, 1.f, 0.15f) };
		static const FEscuderia Audi     { TEXT("AUD"), FLinearColor(0.2f, 0.21f, 0.23f),  FLinearColor(0.9f, 0.1f, 0.15f) };
		static const FEscuderia Cadillac { TEXT("CAD"), FLinearColor(0.05f, 0.05f, 0.06f), FLinearColor(0.86f, 0.7f, 0.36f) };
		static const FEscuderia Alpine   { TEXT("ALP"), FLinearColor(0.02f, 0.18f, 0.55f), FLinearColor(1.f, 0.4f, 0.72f) };
		static const FEscuderia McLaren  { TEXT("MCL"), FLinearColor(0.42f, 0.7f, 0.9f),   FLinearColor(1.f, 0.45f, 0.05f) };
		static const FEscuderia Generico { TEXT("GPR"), FLinearColor(1.f, 0.45f, 0.05f),   FLinearColor(0.08f, 0.08f, 0.1f) };
		if (Nombre.Contains(TEXT("Ferrari")))                                   { return Ferrari; }
		if (Nombre.Contains(TEXT("Red Bull")) || Nombre.Contains(TEXT("RB22"))) { return RedBull; }
		if (Nombre.Contains(TEXT("Mercedes")) || Nombre.Contains(TEXT("W17")))  { return Mercedes; }
		if (Nombre.Contains(TEXT("Aston")) || Nombre.Contains(TEXT("AMR")))     { return Aston; }
		if (Nombre.Contains(TEXT("Audi")))                                      { return Audi; }
		if (Nombre.Contains(TEXT("Cadillac")))                                  { return Cadillac; }
		if (Nombre.Contains(TEXT("Alpine")))                                    { return Alpine; }
		if (Nombre.Contains(TEXT("McLaren")))                                   { return McLaren; }
		return Generico;
	}

	/** Color de acento para la interfaz: el principal, o el secundario si el principal es casi negro. */
	inline FLinearColor Acento(const FEscuderia& E)
	{
		return E.Principal.GetLuminance() < 0.12f ? E.Secundario : E.Principal;
	}

	/** Partes del emblema que se recolorean al cambiar de equipo. */
	struct FPiezas
	{
		UBorder* Fondo = nullptr;
		UBorder* Banda = nullptr;
		UTextBlock* Codigo = nullptr;
	};

	inline void Pintar(const FPiezas& P, const FEscuderia& E)
	{
		if (!P.Fondo) { return; }
		P.Fondo->SetBrush(FSlateRoundedBoxBrush(E.Principal, 6.f, E.Secundario, 1.5f));
		P.Fondo->SetBrushColor(FLinearColor::White);
		P.Banda->SetBrushColor(E.Secundario);
		P.Codigo->SetText(FText::FromString(E.Codigo));
		// texto claro sobre fondos oscuros y al reves
		const float Luz = E.Principal.GetLuminance();
		P.Codigo->SetColorAndOpacity(FSlateColor(Luz > 0.45f ? FLinearColor(0.02f, 0.02f, 0.03f) : FLinearColor::White));
	}

	/** Emblema de Ancho x Alto. Devuelve la caja lista para meter en cualquier panel. */
	inline UWidget* Crear(UWidgetTree* Arbol, const FEscuderia& E, float Ancho, float Alto, int32 TamTexto, FPiezas* OutPiezas = nullptr)
	{
		USizeBox* Caja = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Caja->SetWidthOverride(Ancho);
		Caja->SetHeightOverride(Alto);
		FPiezas P;
		P.Fondo = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		P.Fondo->SetPadding(FMargin(0.f));
		P.Fondo->SetClipping(EWidgetClipping::ClipToBounds);
		Caja->SetContent(P.Fondo);
		UOverlay* O = Arbol->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		P.Fondo->SetContent(O);
		// banda diagonal (girada y mas larga que la placa: el recorte la deja de borde a borde)
		USizeBox* SB = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SB->SetWidthOverride(FMath::Max(3.f, Alto * 0.14f));
		SB->SetHeightOverride(Alto * 2.2f);
		P.Banda = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		SB->SetContent(P.Banda);
		SB->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		SB->SetRenderTransformAngle(35.f);
		SB->SetRenderTranslation(FVector2D(Ancho * 0.4f, 0.f));
		UOverlaySlot* SBan = O->AddChildToOverlay(SB);
		SBan->SetHorizontalAlignment(HAlign_Center);
		SBan->SetVerticalAlignment(VAlign_Center);
		P.Codigo = Arbol->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		FSlateFontInfo Fuente = P.Codigo->GetFont();
		Fuente.Size = TamTexto;
		Fuente.TypefaceFontName = FName(TEXT("Bold"));
		Fuente.LetterSpacing = 30;
		P.Codigo->SetFont(Fuente);
		P.Codigo->SetShadowOffset(FVector2D(1.f, 1.f));
		P.Codigo->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.55f));
		UOverlaySlot* STx = O->AddChildToOverlay(P.Codigo);
		STx->SetHorizontalAlignment(HAlign_Center);
		STx->SetVerticalAlignment(VAlign_Center);
		Pintar(P, E);
		if (OutPiezas) { *OutPiezas = P; }
		return Caja;
	}
}
