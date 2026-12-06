#include "UI/HUDCarreraWidget.h"
#include "UI/EstiloUI.h"
#include "Carrera/CarreraGameMode.h"
#include "Carrera/CarreraPlayerController.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "Vehiculos/CocheF1.h"
#include "UI/MinimapaWidget.h"
#include "UI/VelocimetroWidget.h"
#include "Mundo/CicloDia.h"
#include "Core/CarreraGameInstance.h"

#include "Components/Border.h"
#include "Components/ProgressBar.h"
#include "ChaosVehicleMovementComponent.h"
#include "ChaosWheeledVehicleMovementComponent.h"
#include "Components/Image.h"
#include "Carrera/ZonaPits.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Kismet/GameplayStatics.h"

using namespace EstiloUI;

namespace
{
	UCanvasPanelSlot* Colocar(UCanvasPanel* Lienzo, UWidget* W, const FVector2D& Ancla, const FVector2D& Alineacion, const FVector2D& Posicion)
	{
		UCanvasPanelSlot* S = Lienzo->AddChildToCanvas(W);
		S->SetAnchors(FAnchors(Ancla.X, Ancla.Y));
		S->SetAlignment(Alineacion);
		S->SetPosition(Posicion);
		S->SetAutoSize(true);
		return S;
	}

	void AgregarConMargen(UVerticalBox* Caja, UWidget* W, float Abajo, EHorizontalAlignment Alineacion = HAlign_Fill)
	{
		UVerticalBoxSlot* S = Caja->AddChildToVerticalBox(W);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, Abajo));
		S->SetHorizontalAlignment(Alineacion);
	}
}

void UHUDCarreraWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Lienzo = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Lienzo;

	const UCarreraGameInstance* GIT = GetGameInstance<UCarreraGameInstance>();
	const bool bPantallaDividida = GIT && GIT->GetNumeroJugadores() > 1;
	FilasMaxTorre = bPantallaDividida ? 6 : 10;

	// --- Arriba a la izquierda: torre de posiciones (como en la tele) y debajo vuelta y tiempos
	UVerticalBox* Columna = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	{
		UVerticalBox* Torre = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		// cabecera: vuelta actual
		UBorder* Cab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Cab->SetBrushColor(FLinearColor(0.75f, 0.03f, 0.05f, 0.95f));
		Cab->SetPadding(FMargin(10.f, 3.f));
		TxtCabeceraTorre = Texto(WidgetTree, FText::FromString(TEXT("VUELTA 1/3")), 17);
		Cab->SetContent(TxtCabeceraTorre);
		AgregarConMargen(Torre, Cab, 2.f);
		const float Alto = bPantallaDividida ? 20.f : 24.f;
		const int32 Letra = bPantallaDividida ? 12 : 14;
		for (int32 i = 0; i < FilasMaxTorre; ++i)
		{
			FFilaTorre F;
			F.Fondo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			F.Fondo->SetPadding(FMargin(0.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			F.Fondo->SetContent(H);
			auto Celda = [&](UWidget* W, float Ancho, float IzqPad)
			{
				USizeBox* Sb = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				Sb->SetWidthOverride(Ancho);
				Sb->SetHeightOverride(Alto);
				Sb->SetContent(W);
				UHorizontalBoxSlot* Hs = H->AddChildToHorizontalBox(Sb);
				Hs->SetPadding(FMargin(IzqPad, 0.f, 0.f, 0.f));
				Hs->SetVerticalAlignment(VAlign_Center);
			};
			F.CajaPos = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			F.CajaPos->SetHorizontalAlignment(HAlign_Center);
			F.CajaPos->SetVerticalAlignment(VAlign_Center);
			F.Pos = Texto(WidgetTree, FText::AsNumber(i + 1), Letra, FLinearColor(0.02f, 0.02f, 0.03f));
			F.CajaPos->SetContent(F.Pos);
			Celda(F.CajaPos, Alto + 6.f, 0.f);
			F.Franja = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Celda(F.Franja, 4.f, 0.f);
			F.Dorsal = Texto(WidgetTree, FText::GetEmpty(), Letra - 2, Gris);
			F.Dorsal->SetJustification(ETextJustify::Right);
			Celda(F.Dorsal, 26.f, 2.f);
			F.Nombre = Texto(WidgetTree, FText::GetEmpty(), Letra);
			Celda(F.Nombre, 54.f, 8.f);
			F.Diferencia = Texto(WidgetTree, FText::GetEmpty(), Letra - 1, FLinearColor(0.85f, 0.87f, 0.9f), false);
			F.Diferencia->SetJustification(ETextJustify::Right);
			Celda(F.Diferencia, 78.f, 0.f);
			UVerticalBoxSlot* Vs = Torre->AddChildToVerticalBox(F.Fondo);
			Vs->SetPadding(FMargin(0.f, 0.f, 0.f, 1.f));
			F.Fondo->SetVisibility(ESlateVisibility::Collapsed);
			WidgetsTorre.Add(F.Fondo);
			FilasTorre.Add(F);
		}
		Torre->SetVisibility(ESlateVisibility::Collapsed);
		PanelTorre = Torre;
		AgregarConMargen(Columna, Torre, 12.f, HAlign_Left);
	}
	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TxtVuelta = Texto(WidgetTree, FText::FromString(TEXT("VUELTA 1/3")), 26, Naranja);
	TxtTiempo = Texto(WidgetTree, FormatearTiempo(0.f), 24);
	TxtMejor = Texto(WidgetTree, FText::FromString(TEXT("MEJOR  --:--.---")), 18, Gris);
	Info->AddChildToVerticalBox(TxtVuelta);
	Info->AddChildToVerticalBox(TxtTiempo);
	Info->AddChildToVerticalBox(TxtMejor);
	// reloj del ciclo dia/noche
	TxtReloj = Texto(WidgetTree, FText::GetEmpty(), 16, Gris);
	Info->AddChildToVerticalBox(TxtReloj);
	// posicion en carrera (solo con 2 jugadores)
	TxtPosicion = Texto(WidgetTree, FText::GetEmpty(), 30, Naranja);
	Info->AddChildToVerticalBox(TxtPosicion);
	TxtPosicion->SetVisibility(ESlateVisibility::Collapsed);  // la posicion ya la dice la torre
	Columna->AddChildToVerticalBox(Info);
	Colocar(Lienzo, Columna, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(28.f, 24.f));

	// --- Abajo a la derecha: velocimetro y marcha
	UVerticalBox* Tablero = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TxtVelocidad = Texto(WidgetTree, FText::FromString(TEXT("0")), 72);
	TxtVelocidad->SetJustification(ETextJustify::Right);
	UTextBlock* Unidad = Texto(WidgetTree, FText::FromString(TEXT("KM/H")), 18, Gris);
	Unidad->SetJustification(ETextJustify::Right);
	TxtMarcha = Texto(WidgetTree, FText::FromString(TEXT("N")), 26, Naranja);
	TxtMarcha->SetJustification(ETextJustify::Right);
	// (los textos se siguen actualizando pero el tablero visible es el velocimetro redondo)
	{
		const UCarreraGameInstance* GIV = GetGameInstance<UCarreraGameInstance>();
		const float Lado = (GIV && GIV->GetNumeroJugadores() > 1) ? 190.f : 270.f;
		USizeBox* TamV = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		TamV->SetWidthOverride(Lado);
		TamV->SetHeightOverride(Lado);
		TamV->SetContent(CreateWidget<UVelocimetroWidget>(GetOwningPlayer(), UVelocimetroWidget::StaticClass()));
		Colocar(Lienzo, TamV, FVector2D(1.f, 1.f), FVector2D(1.f, 1.f), FVector2D(-30.f, -24.f));
		Velocimetro = TamV;
	}

	// --- Arriba a la derecha (solo F1): neumaticos, desgaste, compuesto para boxes y DRS
	{
		UBorder* Fondo = EstiloUI::Fondo(WidgetTree);
		UVerticalBox* Caja = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Fondo->SetContent(Caja);
		TxtNeumatico = Texto(WidgetTree, FText::FromString(TEXT("NEUMÁTICOS: MEDIO")), 22);
		TxtDesgaste = Texto(WidgetTree, FText::FromString(TEXT("DESGASTE 0%")), 18, Gris);
		TxtBoxes = Texto(WidgetTree, FText::FromString(TEXT("BOXES: DURO  (1/2/3)")), 16, Gris);
		AgregarConMargen(Caja, TxtNeumatico, 2.f);
		AgregarConMargen(Caja, TxtDesgaste, 2.f);
		AgregarConMargen(Caja, TxtBoxes, 10.f);
		FondoDRS = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Redondo;
		Redondo.DrawAs = ESlateBrushDrawType::RoundedBox;
		Redondo.OutlineSettings.CornerRadii = FVector4(6.f, 6.f, 6.f, 6.f);
		Redondo.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		FondoDRS->SetBrush(Redondo);
		FondoDRS->SetPadding(FMargin(14.f, 4.f));
		FondoDRS->SetHorizontalAlignment(HAlign_Center);
		TxtDRS = Texto(WidgetTree, FText::FromString(TEXT("DRS")), 22);
		FondoDRS->SetContent(TxtDRS);
		AgregarConMargen(Caja, FondoDRS, 0.f, HAlign_Left);
		Colocar(Lienzo, Fondo, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-40.f, 30.f));
		Fondo->SetVisibility(ESlateVisibility::Collapsed);
		PanelF1 = Fondo;
	}

	// --- Abajo a la izquierda: minimapa
	{
		USizeBox* Tam = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
		const bool bDividida = GI && GI->GetNumeroJugadores() > 1;
		Tam->SetWidthOverride(bDividida ? 180.f : 250.f);
		Tam->SetHeightOverride(bDividida ? 180.f : 250.f);
		UMinimapaWidget* Mapa = CreateWidget<UMinimapaWidget>(GetOwningPlayer(), UMinimapaWidget::StaticClass());
		Tam->SetContent(Mapa);
		Colocar(Lienzo, Tam, FVector2D(0.f, 1.f), FVector2D(0.f, 1.f), FVector2D(30.f, -24.f));
		Minimapa = Tam;
	}

	// --- Arriba al centro: retrovisor (lo que ve la camara trasera del coche, en espejo)
	{
		const UCarreraGameInstance* GIR = GetGameInstance<UCarreraGameInstance>();
		const float AnchoR = (GIR && GIR->GetNumeroJugadores() > 1) ? 300.f : 440.f;
		const float AltoR = AnchoR * 200.f / 640.f;
		UBorder* Marco = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Redondo;
		Redondo.DrawAs = ESlateBrushDrawType::RoundedBox;
		Redondo.OutlineSettings.CornerRadii = FVector4(10.f, 10.f, 10.f, 10.f);
		Redondo.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Marco->SetBrush(Redondo);
		Marco->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.025f, 0.95f));
		Marco->SetPadding(FMargin(5.f));
		USizeBox* Tam = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Tam->SetWidthOverride(AnchoR);
		Tam->SetHeightOverride(AltoR);
		ImgRetrovisor = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		// un espejo invierte izquierda y derecha
		ImgRetrovisor->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		FWidgetTransform Espejo;
		Espejo.Scale = FVector2D(-1.f, 1.f);
		ImgRetrovisor->SetRenderTransform(Espejo);
		Tam->SetContent(ImgRetrovisor);
		Marco->SetContent(Tam);
		Colocar(Lienzo, Marco, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 12.f));
		Marco->SetVisibility(ESlateVisibility::Collapsed);
		MarcoRetrovisor = Marco;
		AltoRetrovisor = 12.f + AltoR + 10.f;
	}

	// --- Arriba al centro (debajo del retrovisor): panel de alertas (curva, frenada, boxes)
	{
		PanelAlerta = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Redondo;
		Redondo.DrawAs = ESlateBrushDrawType::RoundedBox;
		Redondo.OutlineSettings.CornerRadii = FVector4(8.f, 8.f, 8.f, 8.f);
		Redondo.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		Redondo.OutlineSettings.Width = 2.f;
		PanelAlerta->SetBrush(Redondo);
		PanelAlerta->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.035f, 0.82f));
		PanelAlerta->SetPadding(FMargin(22.f, 6.f));
		TxtCurva = Texto(WidgetTree, FText::GetEmpty(), 28, Naranja);
		TxtCurva->SetJustification(ETextJustify::Center);
		PanelAlerta->SetContent(TxtCurva);
		SlotAlerta = Colocar(Lienzo, PanelAlerta, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 30.f));
		PanelAlerta->SetVisibility(ESlateVisibility::Collapsed);
	}

	// --- Encima del velocimetro: tipo de cambio y luz de cambio
	{
		const UCarreraGameInstance* GIC = GetGameInstance<UCarreraGameInstance>();
		const float Lado = (GIC && GIC->GetNumeroJugadores() > 1) ? 190.f : 270.f;
		TxtCambio = Texto(WidgetTree, FText::GetEmpty(), 18, Gris);
		TxtCambio->SetJustification(ETextJustify::Center);
		Colocar(Lienzo, TxtCambio, FVector2D(1.f, 1.f), FVector2D(0.5f, 1.f), FVector2D(-30.f - Lado * 0.5f, -24.f - Lado - 4.f));
	}

	// --- Abajo al centro: tablero de a bordo (solo en las vistas interiores)
	{
		const UCarreraGameInstance* GIA = GetGameInstance<UCarreraGameInstance>();
		const float K = (GIA && GIA->GetNumeroJugadores() > 1) ? 0.75f : 1.f;
		UBorder* PanelAB = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Redondo;
		Redondo.DrawAs = ESlateBrushDrawType::RoundedBox;
		Redondo.OutlineSettings.CornerRadii = FVector4(26.f, 26.f, 8.f, 8.f);
		Redondo.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
		PanelAB->SetBrush(Redondo);
		PanelAB->SetBrushColor(FLinearColor(0.015f, 0.017f, 0.022f, 0.88f));
		PanelAB->SetPadding(FMargin(16.f * K, 10.f * K));
		UVerticalBox* Caja = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		PanelAB->SetContent(Caja);

		// LEDs de revoluciones: verdes, rojos y azules al final (hora de cambiar)
		UHorizontalBox* Leds = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 i = 0; i < 15; ++i)
		{
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(17.f * K);
			T->SetHeightOverride(9.f * K);
			UBorder* L = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			FSlateBrush Pildora;
			Pildora.DrawAs = ESlateBrushDrawType::RoundedBox;
			Pildora.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
			L->SetBrush(Pildora);
			T->SetContent(L);
			UHorizontalBoxSlot* Hs = Leds->AddChildToHorizontalBox(T);
			Hs->SetPadding(FMargin(i == 0 ? 0.f : 3.f * K, 0.f, 0.f, 0.f));
			LedsRPM.Add(L);
		}
		AgregarConMargen(Caja, Leds, 8.f * K, HAlign_Center);

		auto Barra = [&](const FLinearColor& Color) -> UWidget*
		{
			UProgressBar* B = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
			FProgressBarStyle Estilo = B->GetWidgetStyle();
			Estilo.BackgroundImage = FSlateColorBrush(FLinearColor(0.08f, 0.09f, 0.11f));
			Estilo.FillImage = FSlateColorBrush(FLinearColor::White);
			Estilo.MarqueeImage = FSlateColorBrush(FLinearColor::White);
			B->SetWidgetStyle(Estilo);
			B->SetBarFillType(EProgressBarFillType::BottomToTop);
			B->SetFillColorAndOpacity(Color);
			B->SetPercent(0.f);
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(12.f * K);
			T->SetHeightOverride(96.f * K);
			T->SetContent(B);
			if (Color.G > Color.R) { BarraGas = B; } else { BarraFreno = B; }
			return T;
		};
		UHorizontalBox* Medio = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Medio->AddChildToHorizontalBox(Barra(FLinearColor(0.1f, 0.9f, 0.3f)))->SetVerticalAlignment(VAlign_Center);
		{
			UVerticalBox* Centro = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			TxtABPosicion = Texto(WidgetTree, FText::GetEmpty(), FMath::RoundToInt(17 * K), FLinearColor(0.f, 0.78f, 1.f));
			TxtABPosicion->SetJustification(ETextJustify::Center);
			TxtABVelocidad = Texto(WidgetTree, FText::FromString(TEXT("0")), FMath::RoundToInt(54 * K));
			TxtABVelocidad->SetJustification(ETextJustify::Center);
			UTextBlock* Kmh = Texto(WidgetTree, FText::FromString(TEXT("KM/H")), FMath::RoundToInt(12 * K), Gris);
			Kmh->SetJustification(ETextJustify::Center);
			AgregarConMargen(Centro, TxtABPosicion, 0.f, HAlign_Center);
			AgregarConMargen(Centro, TxtABVelocidad, 0.f, HAlign_Center);
			AgregarConMargen(Centro, Kmh, 0.f, HAlign_Center);
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(150.f * K);
			T->SetContent(Centro);
			UHorizontalBoxSlot* Hs = Medio->AddChildToHorizontalBox(T);
			Hs->SetPadding(FMargin(10.f * K, 0.f));
			Hs->SetVerticalAlignment(VAlign_Center);
		}
		{
			UBorder* CajaMarcha = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			FSlateBrush R2;
			R2.DrawAs = ESlateBrushDrawType::RoundedBox;
			R2.OutlineSettings.CornerRadii = FVector4(10.f, 10.f, 10.f, 10.f);
			R2.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			R2.OutlineSettings.Width = 2.f;
			R2.OutlineSettings.Color = FSlateColor(FLinearColor(0.f, 0.78f, 1.f));
			CajaMarcha->SetBrush(R2);
			CajaMarcha->SetBrushColor(FLinearColor(0.04f, 0.05f, 0.07f, 1.f));
			CajaMarcha->SetHorizontalAlignment(HAlign_Center);
			CajaMarcha->SetVerticalAlignment(VAlign_Center);
			TxtABMarcha = Texto(WidgetTree, FText::FromString(TEXT("N")), FMath::RoundToInt(56 * K), Naranja);
			CajaMarcha->SetContent(TxtABMarcha);
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(76.f * K);
			T->SetHeightOverride(86.f * K);
			T->SetContent(CajaMarcha);
			UHorizontalBoxSlot* Hs = Medio->AddChildToHorizontalBox(T);
			Hs->SetPadding(FMargin(0.f, 0.f, 12.f * K, 0.f));
			Hs->SetVerticalAlignment(VAlign_Center);
		}
		Medio->AddChildToHorizontalBox(Barra(FLinearColor(1.f, 0.12f, 0.08f)))->SetVerticalAlignment(VAlign_Center);
		AgregarConMargen(Caja, Medio, 6.f * K, HAlign_Center);

		// Tira de marchas: R N 1..8, la actual resaltada
		UHorizontalBox* Marchas = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const TCHAR* Nombres[] = { TEXT("R"), TEXT("N"), TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5"), TEXT("6"), TEXT("7"), TEXT("8") };
		for (int32 i = 0; i < 10; ++i)
		{
			UTextBlock* M = Texto(WidgetTree, FText::FromString(Nombres[i]), FMath::RoundToInt(15 * K), Gris);
			UHorizontalBoxSlot* Hs = Marchas->AddChildToHorizontalBox(M);
			Hs->SetPadding(FMargin(i == 0 ? 0.f : 11.f * K, 0.f, 0.f, 0.f));
			TxtMarchas.Add(M);
		}
		AgregarConMargen(Caja, Marchas, 4.f * K, HAlign_Center);

		TxtABCurva = Texto(WidgetTree, FText::GetEmpty(), FMath::RoundToInt(16 * K), FLinearColor(1.f, 0.75f, 0.1f));
		TxtABCurva->SetJustification(ETextJustify::Center);
		AgregarConMargen(Caja, TxtABCurva, 0.f, HAlign_Center);

		Colocar(Lienzo, PanelAB, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -14.f));
		PanelAB->SetVisibility(ESlateVisibility::Collapsed);
		PanelABordo = PanelAB;
	}

	// --- Centro: cuenta atras y mensajes
	TxtCentro = Texto(WidgetTree, FText::GetEmpty(), 110, Naranja);
	TxtCentro->SetJustification(ETextJustify::Center);
	Colocar(Lienzo, TxtCentro, FVector2D(0.5f, 0.3f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	TxtMensaje = Texto(WidgetTree, FText::GetEmpty(), 34);
	TxtMensaje->SetJustification(ETextJustify::Center);
	Colocar(Lienzo, TxtMensaje, FVector2D(0.5f, 0.45f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);

	// --- Semaforo de salida estilo F1: 5 luces rojas que se encienden de una en una y se apagan a la vez
	{
		UBorder* Marco = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FSlateBrush Redondo;
		Redondo.DrawAs = ESlateBrushDrawType::RoundedBox;
		Redondo.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
		Marco->SetBrush(Redondo);
		Marco->SetBrushColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.85f));
		Marco->SetPadding(FMargin(18.f, 14.f));
		UHorizontalBox* Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Marco->SetContent(Fila);
		for (int32 i = 0; i < 5; ++i)
		{
			USizeBox* Tam = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Tam->SetWidthOverride(64.f);
			Tam->SetHeightOverride(64.f);
			UBorder* Luz = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Luz->SetBrush(Redondo);
			Luz->SetBrushColor(FLinearColor(0.12f, 0.02f, 0.02f));
			Tam->SetContent(Luz);
			UHorizontalBoxSlot* S = Fila->AddChildToHorizontalBox(Tam);
			S->SetPadding(FMargin(i == 0 ? 0.f : 14.f, 0.f, 0.f, 0.f));
			LucesSemaforo.Add(Luz);
		}
		Colocar(Lienzo, Marco, FVector2D(0.5f, 0.26f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);  // debajo del retrovisor
		Marco->SetVisibility(ESlateVisibility::Collapsed);
		PanelSemaforo = Marco;
	}

	// --- Menu de pausa
	{
		UBorder* Fondo = EstiloUI::Fondo(WidgetTree);
		UVerticalBox* Caja = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Fondo->SetContent(Caja);
		AgregarConMargen(Caja, Texto(WidgetTree, FText::FromString(TEXT("PAUSA")), 48, Naranja), 20.f, HAlign_Center);
		UButton* BContinuar = Boton(WidgetTree, FText::FromString(TEXT("Continuar")), 24, true);
		UButton* BReiniciar = Boton(WidgetTree, FText::FromString(TEXT("Reiniciar carrera")), 24);
		UButton* BMenu = Boton(WidgetTree, FText::FromString(TEXT("Menú principal")), 24);
		AgregarConMargen(Caja, BContinuar, 10.f);
		AgregarConMargen(Caja, BReiniciar, 10.f);
		AgregarConMargen(Caja, BMenu, 0.f);
		BContinuar->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarContinuar);
		BReiniciar->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarReiniciar);
		BMenu->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarMenu);
		Colocar(Lienzo, Fondo, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		Fondo->SetVisibility(ESlateVisibility::Collapsed);
		PanelPausa = Fondo;
	}

	// --- Pantalla final
	{
		UBorder* Fondo = EstiloUI::Fondo(WidgetTree);
		UVerticalBox* Caja = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Fondo->SetContent(Caja);
		AgregarConMargen(Caja, Texto(WidgetTree, FText::FromString(TEXT("¡CARRERA TERMINADA!")), 44, Naranja), 16.f, HAlign_Center);
		TxtResultados = Texto(WidgetTree, FText::GetEmpty(), 22, Blanco, false);
		TxtResultados->SetJustification(ETextJustify::Center);
		AgregarConMargen(Caja, TxtResultados, 22.f, HAlign_Center);
		UButton* BRepetir = Boton(WidgetTree, FText::FromString(TEXT("Correr otra vez")), 24, true);
		UButton* BMenu = Boton(WidgetTree, FText::FromString(TEXT("Menú principal")), 24);
		AgregarConMargen(Caja, BRepetir, 10.f);
		AgregarConMargen(Caja, BMenu, 0.f);
		BRepetir->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarReiniciar);
		BMenu->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarMenu);
		Colocar(Lienzo, Fondo, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		Fondo->SetVisibility(ESlateVisibility::Collapsed);
		PanelFinal = Fondo;
	}
}

void UHUDCarreraWidget::MostrarMensaje(const FText& Mensaje, float Duracion)
{
	TxtMensaje->SetText(Mensaje);
	FinMensaje = GetWorld() ? GetWorld()->GetRealTimeSeconds() + Duracion : 0.f;
}

void UHUDCarreraWidget::AlCompletarVuelta(ACarreraVehiculo* Vehiculo, int32 Vuelta, float Tiempo)
{
	if (Vehiculo != GetOwningPlayerPawn())
	{
		return;
	}
	const ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	FString Texto = FString::Printf(TEXT("VUELTA %d  %s"), Vuelta, *FormatearTiempo(Tiempo).ToString());
	if (Vehiculo->MejorVuelta > 0.f && FMath::IsNearlyEqual(Vehiculo->MejorVuelta, Tiempo) && Vuelta > 1)
	{
		Texto += TEXT("\n¡VUELTA RÁPIDA!");
	}
	if (GM && Vuelta == GM->NumeroVueltas - 1)
	{
		Texto += TEXT("\n¡ÚLTIMA VUELTA!");
	}
	MostrarMensaje(FText::FromString(Texto), 3.f);
}

void UHUDCarreraWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	ACarreraVehiculo* Vehiculo = Cast<ACarreraVehiculo>(GetOwningPlayerPawn());
	const ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer());

	if (GM && !bEnlazado)
	{
		GM->AlCompletarVuelta.AddDynamic(this, &UHUDCarreraWidget::AlCompletarVuelta);
		bEnlazado = true;
	}

	const int32 TotalVueltas = GM ? GM->NumeroVueltas : 3;

	if (Vehiculo)
	{
		TxtVuelta->SetText(FText::FromString(FString::Printf(TEXT("VUELTA %d/%d"), FMath::Clamp(Vehiculo->VueltaActual, 1, TotalVueltas), TotalVueltas)));
		TxtTiempo->SetText(FormatearTiempo(Vehiculo->GetTiempoVueltaActual()));
		if (const ACicloDia* Ciclo = ACicloDia::Buscar(GetWorld()))
		{
			const int32 Minutos = FMath::FloorToInt(Ciclo->Hora * 60.f);
			TxtReloj->SetText(FText::FromString(FString::Printf(TEXT("HORA  %02d:%02d  %s"), Minutos / 60 % 24, Minutos % 60,
				Ciclo->EsDeNoche() ? TEXT("NOCHE") : TEXT(""))));
		}
		TxtMejor->SetText(FText::FromString(FString::Printf(TEXT("MEJOR  %s"),
			Vehiculo->MejorVuelta > 0.f ? *FormatearTiempo(Vehiculo->MejorVuelta).ToString() : TEXT("--:--.---"))));

		// Torre de posiciones (4 veces por segundo)
		TxtCabeceraTorre->SetText(FText::FromString(FString::Printf(TEXT("VUELTA %d/%d"), FMath::Clamp(Vehiculo->VueltaActual, 1, TotalVueltas), TotalVueltas)));
		if (GM && GetWorld()->GetRealTimeSeconds() >= SiguienteTorre)
		{
			SiguienteTorre = GetWorld()->GetRealTimeSeconds() + 0.25f;
			ActualizarTorre(GM, Vehiculo);
		}

		// Aviso de curva: a menos de 160 m de una curva fuerte y yendo deprisa
		{
			float Dist = 0.f, Angulo = 0.f;
			int32 Sentido = 1, NumCurva = 0;
			FString Aviso;
			FString AvisoTablero;
			const bool bHayCurva = GM && GM->GetProximaCurva(Vehiculo, Dist, Sentido, Angulo, &NumCurva);
			if (bHayCurva && Dist < 60000.f)
			{
				AvisoTablero = FString::Printf(TEXT("CURVA %d   %s   %d m"), NumCurva, Sentido > 0 ? TEXT(">>") : TEXT("<<"),
					FMath::RoundToInt(Dist / 100.f / 10.f) * 10);
			}
			TxtABCurva->SetText(FText::FromString(AvisoTablero));
			if (bHayCurva && Vehiculo->GetVelocidadKmh() > 60.f && Dist < 16000.f)
			{
				const FString Flecha = Sentido > 0 ? FString::Printf(TEXT("CURVA %d  DERECHA  >>"), NumCurva) : FString::Printf(TEXT("<<  CURVA %d  IZQUIERDA"), NumCurva);
				const FString Metros = Dist >= 1500.f ? FString::Printf(TEXT("   %d m"), FMath::RoundToInt(Dist / 100.f / 10.f) * 10) : FString();
				Aviso = FString::Printf(TEXT("%s%s%s"), *Flecha, *Metros,
					(Angulo >= 70.f && Vehiculo->GetVelocidadKmh() > 120.f) ? TEXT("\n¡FRENA!") : TEXT(""));
				const bool bFuerte = Angulo >= 70.f;
				TxtCurva->SetColorAndOpacity(FSlateColor(bFuerte ? FLinearColor(1.f, 0.15f, 0.1f) : FLinearColor(1.f, 0.6f, 0.1f)));
			}
			// en el carril de boxes: distancia hasta el box
			if (const ACocheF1* F1Box = Cast<ACocheF1>(Vehiculo))
			{
				if (F1Box->IsLimitadorBoxes() && !F1Box->IsEnParada())
				{
					float Mejor = TNumericLimits<float>::Max();
					const FVector Delante = Vehiculo->GetActorForwardVector();
					for (TActorIterator<AZonaPits> It(GetWorld()); It; ++It)
					{
						const FVector A = It->GetActorLocation() - Vehiculo->GetActorLocation();
						if (FVector::DotProduct(A, Delante) > -300.f)
						{
							Mejor = FMath::Min(Mejor, A.Size2D());
						}
					}
					if (Mejor < 60000.f)
					{
						Aviso = FString::Printf(TEXT("PIT BOX   %d m\nLIMITADOR 80 KM/H"), FMath::RoundToInt(Mejor / 100.f));
						TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.1f)));
					}
				}
			}
			// Avisos del equipo (por encima de la curva): reventon y "box, box"
			PanelAlerta->SetBrushColor(FLinearColor(0.03f, 0.03f, 0.035f, 0.82f));
			if (const ACocheF1* F1Av = Cast<ACocheF1>(Vehiculo))
			{
				const bool bParpadeo = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.5f) < 0.3f;
				const int32 PctDesgaste = FMath::RoundToInt(F1Av->GetDesgaste() * 100.f);
				const bool bEnBoxes = F1Av->IsLimitadorBoxes() || F1Av->IsEnParada();
				const float DistEntrada = GM ? GM->GetDistanciaEntradaBoxes(Vehiculo) : -1.f;
				const FString Entrada = DistEntrada >= 0.f && DistEntrada < 1500.f
					? FString::Printf(TEXT("\nENTRADA A BOXES EN %d m"), FMath::RoundToInt(DistEntrada / 10.f) * 10)
					: FString(TEXT("\nENTRA A BOXES AL FINAL DE LA VUELTA"));
				if (F1Av->IsPinchado() && !bEnBoxes)
				{
					static const TCHAR* NombresRueda[] = { TEXT("DELANTERO IZQUIERDO"), TEXT("DELANTERO DERECHO"), TEXT("TRASERO IZQUIERDO"), TEXT("TRASERO DERECHO") };
					FString Rueda = TEXT("");
					if (const UChaosWheeledVehicleMovementComponent* MovA = Cast<UChaosWheeledVehicleMovementComponent>(Vehiculo->GetVehicleMovementComponent()))
					{
						const int32 R = F1Av->GetRuedaPinchada();
						if (MovA->WheelSetups.IsValidIndex(R))
						{
							const FString Hueso = MovA->WheelSetups[R].BoneName.ToString();
							Rueda = FString(Hueso.Contains(TEXT("Front")) ? TEXT("DELANTERO ") : TEXT("TRASERO ")) + (Hueso.Contains(TEXT("Left")) ? TEXT("IZQUIERDO") : TEXT("DERECHO"));
						}
					}
					Aviso = FString::Printf(TEXT("¡REVENTÓN!  %s%s"), *Rueda, *Entrada);
					TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor::White));
					PanelAlerta->SetBrushColor(bParpadeo ? FLinearColor(0.75f, 0.03f, 0.03f, 0.92f) : FLinearColor(0.35f, 0.01f, 0.01f, 0.9f));
				}
				else if (PctDesgaste >= 70 && !bEnBoxes && !Vehiculo->bCarreraTerminada)
				{
					Aviso = FString::Printf(TEXT("BOX, BOX  ·  NEUMÁTICOS AL %d%%%s"), PctDesgaste, *Entrada);
					TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor::White));
					PanelAlerta->SetBrushColor(bParpadeo ? FLinearColor(0.85f, 0.3f, 0.02f, 0.92f) : FLinearColor(0.4f, 0.13f, 0.01f, 0.9f));
				}
				else if (PctDesgaste >= 50 && !bEnBoxes && Aviso.IsEmpty() && !Vehiculo->bCarreraTerminada)
				{
					Aviso = FString::Printf(TEXT("NEUMÁTICOS AL %d%%  ·  PREPARA LA PARADA"), PctDesgaste);
					TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.2f)));
				}
			}
			TxtCurva->SetText(FText::FromString(Aviso));
			PanelAlerta->SetVisibility(Aviso.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}

		// Retrovisor
		{
			UTextureRenderTarget2D* RT = Vehiculo->GetRetrovisor();
			const bool bVer = Vehiculo->IsRetrovisorVisible();
			MarcoRetrovisor->SetVisibility(bVer ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (bVer && RetrovisorAsignado != RT)
			{
				ImgRetrovisor->SetBrushResourceObject(RT);
				RetrovisorAsignado = RT;
			}
			SlotAlerta->SetPosition(FVector2D(0.f, bVer ? AltoRetrovisor : 30.f));
		}

		// Cambio manual: aviso al empezar y luz de cambio cerca del corte de inyeccion
		{
			const bool bJ2c = GetOwningLocalPlayer() && GetOwningLocalPlayer()->GetLocalPlayerIndex() == 1;
			if (Vehiculo->IsCambioManual())
			{
				const bool bSube = Vehiculo->GetFraccionRPM() > 0.93f && Vehiculo->GetMarcha() > 0 && Vehiculo->GetMarcha() < 8;
				const bool bParpadeo = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.25f) < 0.15f;
				TxtCambio->SetText(FText::FromString(bSube ? TEXT("¡SUBE MARCHA!") : TEXT("MANUAL")));
				TxtCambio->SetColorAndOpacity(FSlateColor(bSube ? (bParpadeo ? FLinearColor(1.f, 0.1f, 0.1f) : FLinearColor(0.3f, 0.6f, 1.f)) : Gris));
				if (!bAvisoCambio)
				{
					bAvisoCambio = true;
					MostrarMensaje(FText::FromString(bJ2c ? TEXT("CAMBIO MANUAL:  RE PÁG sube  ·  AV PÁG baja")
						: TEXT("CAMBIO MANUAL:  SHIFT sube  ·  CTRL baja  ·  M automático")), 5.f);
				}
			}
			else
			{
				TxtCambio->SetText(FText::FromString(TEXT("AUTOMÁTICO")));
				TxtCambio->SetColorAndOpacity(FSlateColor(Gris));
			}
		}

		TxtVelocidad->SetText(FText::AsNumber(FMath::RoundToInt(Vehiculo->GetVelocidadKmh())));

		// Tablero de a bordo en las vistas interiores (cabina, T-cam, morro, ponton, onboard)
		{
			const bool bABordo = Vehiculo->GetModoCamara() >= 3;
			PanelABordo->SetVisibility(bABordo ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Velocimetro->SetVisibility(bABordo ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			TxtCambio->SetVisibility(bABordo ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			if (bABordo)
			{
				const float Rpm = Vehiculo->GetFraccionRPM();
				const bool bParpadeo = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.2f) < 0.1f;
				const int32 Encendidos = FMath::Clamp(FMath::RoundToInt((Rpm - 0.45f) / 0.5f * LedsRPM.Num()), 0, LedsRPM.Num());
				const bool bTodosAzul = Rpm > 0.95f;
				for (int32 i = 0; i < LedsRPM.Num(); ++i)
				{
					FLinearColor C = i < 5 ? FLinearColor(0.1f, 0.95f, 0.25f) : (i < 10 ? FLinearColor(1.f, 0.1f, 0.08f) : FLinearColor(0.25f, 0.45f, 1.f));
					if (bTodosAzul)
					{
						C = bParpadeo ? FLinearColor(0.3f, 0.5f, 1.f) : FLinearColor(0.05f, 0.06f, 0.09f);
					}
					else if (i >= Encendidos)
					{
						C = FLinearColor(0.07f, 0.08f, 0.1f);
					}
					LedsRPM[i]->SetBrushColor(C);
				}
				if (UChaosVehicleMovementComponent* Mov = Vehiculo->GetVehicleMovementComponent())
				{
					BarraGas->SetPercent(Mov->GetThrottleInput());
					BarraFreno->SetPercent(FMath::Max(Mov->GetBrakeInput(), Mov->GetHandbrakeInput() ? 1.f : 0.f));
				}
				TxtABVelocidad->SetText(FText::AsNumber(FMath::RoundToInt(Vehiculo->GetVelocidadKmh())));
				const int32 M = Vehiculo->GetMarcha();
				TxtABMarcha->SetText(FText::FromString(M < 0 ? TEXT("R") : (M == 0 ? TEXT("N") : FString::FromInt(M))));
				const int32 Activa = M < 0 ? 0 : FMath::Clamp(M + 1, 1, 9);
				for (int32 i = 0; i < TxtMarchas.Num(); ++i)
				{
					TxtMarchas[i]->SetColorAndOpacity(FSlateColor(i == Activa ? FLinearColor(0.f, 0.78f, 1.f) : FLinearColor(0.35f, 0.37f, 0.42f)));
				}
				const int32 Coches = GM ? GM->GetNumeroCoches() : 1;
				TxtABPosicion->SetText(Coches > 1 ? FText::FromString(FString::Printf(TEXT("P%d / %d"), GM->GetPosicion(Vehiculo), Coches))
					: FText::FromString(Vehiculo->IsCambioManual() ? TEXT("MANUAL") : TEXT("AUTO")));
			}
		}
		const int32 Marcha = Vehiculo->GetMarcha();
		TxtMarcha->SetText(FText::FromString(Marcha < 0 ? TEXT("R") : (Marcha == 0 ? TEXT("N") : FString::Printf(TEXT("%dª"), Marcha))));

		// Aviso al cambiar de camara
		if (Vehiculo->GetModoCamara() != UltimoModoCamara)
		{
			UltimoModoCamara = Vehiculo->GetModoCamara();
			MostrarMensaje(Vehiculo->GetNombreCamara(), 1.2f);
		}

		ACocheF1* F1 = Cast<ACocheF1>(Vehiculo);
		PanelF1->SetVisibility(F1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (F1)
		{
			const int32 Pct = FMath::RoundToInt(F1->GetDesgaste() * 100.f);
			TxtNeumatico->SetText(FText::Format(FText::FromString(TEXT("NEUMÁTICOS: {0}")), ACocheF1::NombreNeumatico(F1->GetNeumatico())));
			TxtNeumatico->SetColorAndOpacity(FSlateColor(ACocheF1::ColorNeumatico(F1->GetNeumatico())));
			TxtDesgaste->SetText(FText::FromString(FString::Printf(TEXT("DESGASTE %d%%   AGARRE %d%%"), Pct, FMath::RoundToInt(F1->GetFactorAgarre() * 100.f))));
			TxtDesgaste->SetColorAndOpacity(FSlateColor(Pct >= 75 ? FLinearColor(1.f, 0.15f, 0.1f) : (Pct >= 45 ? FLinearColor(1.f, 0.75f, 0.1f) : Gris)));
			// el J2 tiene otras teclas (flechas + Enter + 8/9/0) o el mando
			const bool bJ2 = GetOwningLocalPlayer() && GetOwningLocalPlayer()->GetLocalPlayerIndex() == 1;
			TxtBoxes->SetText(FText::Format(FText::FromString(bJ2 ? TEXT("PARA BOXES: {0}   (8 / 9 / 0)") : TEXT("PARA BOXES: {0}   (1 / 2 / 3)")),
				ACocheF1::NombreNeumatico(F1->GetNeumaticoBoxes())));
			const bool bDRS = F1->IsDRSAbierto();
			FondoDRS->SetBrushColor(bDRS ? FLinearColor(0.05f, 0.75f, 0.2f) : FLinearColor(0.15f, 0.15f, 0.17f, 0.9f));
			TxtDRS->SetText(FText::FromString(bDRS ? TEXT("DRS ABIERTO") : (bJ2 ? TEXT("DRS  (ENTER / RB)") : TEXT("DRS  (E)"))));
			TxtDRS->SetColorAndOpacity(FSlateColor(bDRS ? Blanco : Gris));

			if (F1->IsEnParada())
			{
				MostrarMensaje(FText::FromString(FString::Printf(TEXT("PIT STOP\nCambiando a %s...  %.1f s"),
					*ACocheF1::NombreNeumatico(F1->GetNeumaticoBoxes()).ToString(), F1->GetSegundosParada())), 0.2f);
				bEstabaEnParada = true;
				bAvisoDesgaste = false;
			}
			else if (bEstabaEnParada)
			{
				bEstabaEnParada = false;
				MostrarMensaje(FText::Format(FText::FromString(TEXT("¡NEUMÁTICOS {0} PUESTOS! ¡SAL!")), ACocheF1::NombreNeumatico(F1->GetNeumatico())), 2.f);
			}
			else if (F1->IsEnZonaBoxes() && !Vehiculo->bCarreraTerminada && Vehiculo->VueltaActual > 0)
			{
				MostrarMensaje(FText::FromString(TEXT("BOX: frena y detente para cambiar neumáticos")), 0.2f);
			}
			if (F1->IsPinchado() && !bAvisoPinchazo)
			{
				bAvisoPinchazo = true;
				MostrarMensaje(FText::FromString(TEXT("¡REVENTÓN DE NEUMÁTICO!")), 2.5f);
			}
			else if (!F1->IsPinchado())
			{
				bAvisoPinchazo = false;
			}
			if (F1->IsLimitadorBoxes() != bLimitadorAvisado)
			{
				bLimitadorAvisado = F1->IsLimitadorBoxes();
				if (bLimitadorAvisado)
				{
					MostrarMensaje(FText::FromString(TEXT("LIMITADOR DE BOXES  80 KM/H")), 2.f);
				}
			}
			if (Pct >= 70 && !bAvisoDesgaste)
			{
				bAvisoDesgaste = true;
				MostrarMensaje(FText::FromString(TEXT("BOX, BOX: neumáticos gastados")), 2.5f);
			}
		}

		if (Vehiculo->bCarreraTerminada && !bFinalMostrado)
		{
			MostrarFinal(Vehiculo);
		}
	}

	// Semaforo de F1: una luz roja por segundo; cuando se apagan todas, ¡salida!
	FText Centro = FText::GetEmpty();
	int32 LucesEncendidas = 0;
	bool bMostrarSemaforo = false;
	if (GM && GM->bUsarCuentaAtras)
	{
		if (!GM->HaDadoSalida())
		{
			const float Faltan = GM->GetSegundosParaSalida();
			if (Faltan > 0.f && Faltan <= GM->DuracionCuentaAtras)
			{
				bMostrarSemaforo = true;
				LucesEncendidas = FMath::Clamp(FMath::FloorToInt(GM->DuracionCuentaAtras - Faltan) + 1, 0, 5);
			}
		}
		else if (GM->GetSegundosDesdeSalida() < 1.2f)
		{
			bMostrarSemaforo = true;
			Centro = FText::FromString(TEXT("¡YA!"));
		}
	}
	PanelSemaforo->SetVisibility(bMostrarSemaforo ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	for (int32 i = 0; i < LucesSemaforo.Num(); ++i)
	{
		LucesSemaforo[i]->SetBrushColor(i < LucesEncendidas ? FLinearColor(1.f, 0.03f, 0.02f) : FLinearColor(0.12f, 0.02f, 0.02f));
	}
	TxtCentro->SetText(Centro);

	if (GetWorld() && GetWorld()->GetRealTimeSeconds() > FinMensaje)
	{
		TxtMensaje->SetText(FText::GetEmpty());
	}

	const bool bPausa = PC && PC->EstaEnPausa();
	PanelPausa->SetVisibility(bPausa ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
}

void UHUDCarreraWidget::MostrarFinal(ACarreraVehiculo* Vehiculo)
{
	bFinalMostrado = true;

	FString Resultado;
	float Total = 0.f;
	for (int32 i = 0; i < Vehiculo->TiemposVuelta.Num(); ++i)
	{
		Total += Vehiculo->TiemposVuelta[i];
		Resultado += FString::Printf(TEXT("Vuelta %d:   %s\n"), i + 1, *FormatearTiempo(Vehiculo->TiemposVuelta[i]).ToString());
	}
	if (const ACarreraGameMode* GMF = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		if (GMF->GetNumeroCoches() > 1)
		{
			const int32 Pos = GMF->GetPosicion(Vehiculo);
			Resultado = (Pos == 1 ? FString(TEXT("¡GANASTE!  1.º\n\n")) : FString::Printf(TEXT("%d.º puesto\n\n"), Pos)) + Resultado;
		}
	}
	Resultado += FString::Printf(TEXT("\nTiempo total:   %s\nMejor vuelta:   %s"),
		*FormatearTiempo(Total).ToString(), *FormatearTiempo(Vehiculo->MejorVuelta).ToString());
	if (const ACocheF1* F1 = Cast<ACocheF1>(Vehiculo))
	{
		Resultado += FString::Printf(TEXT("\nParadas en boxes:   %d"), F1->NumeroParadas);
	}
	TxtResultados->SetText(FText::FromString(Resultado));
	PanelFinal->SetVisibility(ESlateVisibility::Visible);

	if (ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer()))
	{
		PC->MostrarCursor(true);
	}
}

void UHUDCarreraWidget::AlPulsarContinuar()
{
	if (ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer()))
	{
		PC->AlternarPausa();
	}
}

void UHUDCarreraWidget::AlPulsarReiniciar()
{
	if (ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer()))
	{
		PC->ReiniciarCarrera();
	}
}

void UHUDCarreraWidget::AlPulsarMenu()
{
	if (ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer()))
	{
		PC->IrAlMenu();
	}
}

void UHUDCarreraWidget::ActualizarTorre(ACarreraGameMode* GM, ACarreraVehiculo* Yo)
{
	TArray<ACarreraVehiculo*> Orden;
	GM->GetClasificacion(Orden);
	PanelTorre->SetVisibility(Orden.Num() > 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	TxtVuelta->SetVisibility(Orden.Num() > 1 ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	// si el jugador queda fuera de las filas visibles, la ultima fila es la suya
	TArray<int32> Mostrar;
	const int32 MiIndice = Orden.IndexOfByKey(Yo);
	for (int32 i = 0; i < Orden.Num() && Mostrar.Num() < FilasMaxTorre; ++i)
	{
		Mostrar.Add(i);
	}
	if (MiIndice >= FilasMaxTorre && Mostrar.Num() > 0)
	{
		Mostrar.Last() = MiIndice;
	}
	const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
	const bool bVarios = GI && GI->GetNumeroJugadores() > 1;
	const bool bCarrera = GM->HaDadoSalida();

	for (int32 f = 0; f < FilasTorre.Num(); ++f)
	{
		FFilaTorre& F = FilasTorre[f];
		if (!Mostrar.IsValidIndex(f))
		{
			F.Fondo->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const int32 i = Mostrar[f];
		ACarreraVehiculo* C = Orden[i];
		const bool bYo = C == Yo;
		F.Fondo->SetVisibility(ESlateVisibility::HitTestInvisible);
		F.Fondo->SetBrushColor(bYo ? FLinearColor(0.f, 0.55f, 0.85f, 0.92f) : FLinearColor(0.02f, 0.025f, 0.035f, 0.82f));
		F.CajaPos->SetBrushColor(i == 0 ? FLinearColor(1.f, 0.8f, 0.1f) : FLinearColor(0.93f, 0.94f, 0.96f));
		F.Pos->SetText(FText::AsNumber(i + 1));
		F.Franja->SetBrushColor(C->ColorEquipo);

		FString Nombre = C->NombrePiloto;
		int32 Dorsal = C->Dorsal;
		if (!C->EsBot())
		{
			const APlayerController* PCc = Cast<APlayerController>(C->GetController());
			const int32 Indice = (PCc && PCc->GetLocalPlayer()) ? PCc->GetLocalPlayer()->GetLocalPlayerIndex() : 0;
			Nombre = bVarios ? FString::Printf(TEXT("J%d"), Indice + 1) : FString(TEXT("T\u00DA"));
			Dorsal = Indice == 0 ? 9 : 22;
		}
		F.Dorsal->SetText(Dorsal > 0 ? FText::AsNumber(Dorsal) : FText::GetEmpty());
		F.Nombre->SetText(FText::FromString(Nombre));
		F.Dorsal->SetColorAndOpacity(FSlateColor(bYo ? Blanco : Gris));

		FString Dif;
		if (C->bCarreraTerminada)
		{
			Dif = TEXT("META");
		}
		else if (i == 0)
		{
			Dif = bCarrera ? TEXT("L\u00CDDER") : TEXT("");
		}
		else if (bCarrera)
		{
			int32 Vueltas = 0;
			const float Seg = GM->GetDiferencia(C, Orden[0], Vueltas);
			Dif = Vueltas > 0 ? FString::Printf(TEXT("+%d VTA"), Vueltas) : FString::Printf(TEXT("+%.1f"), Seg);
		}
		if (const ACocheF1* F1 = Cast<ACocheF1>(C))
		{
			if (F1->IsLimitadorBoxes())
			{
				Dif = TEXT("BOX");
			}
		}
		F.Diferencia->SetText(FText::FromString(Dif));
	}
}
