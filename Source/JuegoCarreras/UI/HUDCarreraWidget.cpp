#include "UI/HUDCarreraWidget.h"
#include "Core/AjustesJuego.h"
#include "Core/Medidor.h"
#include "Core/AjustesGraficos.h"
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
#include "Misc/CommandLine.h"
#include "Carrera/ReproductorCarrera.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundBase.h"
#include "UI/Escuderias.h"
#include "UI/VistaNeumatico.h"
#include "UI/AjustesWidget.h"
#include "Misc/App.h"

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

	// raiz fija (ajustes, a tamano real) > lienzo del HUD (se escala con TAMANO DEL HUD de accesibilidad)
	UCanvasPanel* RaizFija = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = RaizFija;
	RaizAjustes = RaizFija;
	UCanvasPanel* Lienzo = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	SlotLienzo = RaizFija->AddChildToCanvas(Lienzo);
	SlotLienzo->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	SlotLienzo->SetOffsets(FMargin(0.f));
	Lienzo->SetRenderTransformPivot(FVector2D::ZeroVector);
	RaizHUD = Lienzo;

	const UCarreraGameInstance* GIT = GetGameInstance<UCarreraGameInstance>();
	const bool bPantallaDividida = GIT && GIT->GetNumeroJugadores() > 1;
	bHUDDividido = bPantallaDividida;
	FilasMaxTorre = bPantallaDividida ? 7 : 15;

	// --- Lluvia en pantalla (debajo de todo el HUD)
	bLluviaHUD = UCarreraGameInstance::HayLluvia(this);
	if (bLluviaHUD)
	{
		for (int32 k = 0; k < 80; ++k)
		{
			UBorder* L = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			L->SetBrushColor(FLinearColor(0.82f, 0.88f, 1.f, 0.f));
			L->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
			L->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* SL = Lienzo->AddChildToCanvas(L);
			SL->SetAlignment(FVector2D(0.5f, 0.5f));
			TrazosLluvia.Add(L);
			SlotsTrazos.Add(SL);
			DatosTrazos.Add(FVector4(FMath::FRand(), FMath::FRand(), FMath::FRandRange(0.9f, 1.5f), FMath::FRandRange(30.f, 75.f)));
		}
		for (int32 k = 0; k < 22; ++k)
		{
			const float Tam = FMath::FRandRange(8.f, 30.f);
			UBorder* G = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			G->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Tam * 0.5f, FLinearColor(1.f, 1.f, 1.f, 0.28f), 1.2f));
			G->SetBrushColor(FLinearColor(0.7f, 0.78f, 0.9f, 0.f));
			G->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* SG = Lienzo->AddChildToCanvas(G);
			SG->SetAlignment(FVector2D(0.5f, 0.5f));
			SG->SetSize(FVector2D(Tam, Tam * 1.15f));
			GotasPantalla.Add(G);
			SlotsGotas.Add(SG);
			TamGotas.Add(Tam);
			// edad negativa: aparecen escalonadas
			DatosGotas.Add(FVector4(FMath::FRand(), FMath::FRand(), -FMath::FRandRange(0.f, 3.f), FMath::FRandRange(1.2f, 3.2f)));
		}
	}

	// --- Arriba a la izquierda: torre de posiciones (como en la tele) y debajo vuelta y tiempos
	UVerticalBox* Columna = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	{
		// Torre en una sola placa de cristal oscuro: cabecera con la marca del juego, vuelta, modo y filas
		UBorder* Placa = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Placa->SetBrush(EstiloUI::PincelCristal(10.f));
		Placa->SetBrushColor(FLinearColor(0.012f, 0.016f, 0.03f, 0.84f));
		Placa->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		UVerticalBox* Torre = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Placa->SetContent(Torre);
		const float AnchoTorre = bPantallaDividida ? 230.f : 270.f;
		{
			// fila 1: marca "GP" (paralelogramo rojo) y sesion
			UBorder* Cab = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Cab->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, FVector4(10.f, 10.f, 0.f, 0.f)));
			Cab->SetBrushColor(FLinearColor(0.035f, 0.045f, 0.075f, 0.95f));
			Cab->SetPadding(FMargin(10.f, 6.f, 12.f, 6.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Cab->SetContent(H);
			UBorder* Marca = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Marca->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
			Marca->SetBrushColor(FLinearColor(0.85f, 0.05f, 0.08f));
			Marca->SetPadding(FMargin(7.f, 0.f, 9.f, 0.f));
			Marca->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(1.f, 1.f), FVector2D(-0.25f, 0.f), 0.f));
			UTextBlock* TxtMarca = Texto(WidgetTree, FText::FromString(TEXT("GP")), 15);
			TxtMarca->SetFont(EstiloUI::FuenteCifras(15));
			Marca->SetContent(TxtMarca);
			H->AddChildToHorizontalBox(Marca)->SetVerticalAlignment(VAlign_Center);
			UTextBlock* Sesion = Texto(WidgetTree, FText::FromString(TEXT("CARRERA")), 17, FLinearColor(0.9f, 0.93f, 0.97f));
			Sesion->SetJustification(ETextJustify::Right);
			UHorizontalBoxSlot* SS = H->AddChildToHorizontalBox(Sesion);
			SS->SetSize(ESlateSizeRule::Fill);
			SS->SetVerticalAlignment(VAlign_Center);
			Torre->AddChildToVerticalBox(Cab);
			// fila 2: vuelta
			TxtCabeceraTorre = Texto(WidgetTree, FText::FromString(TEXT("VUELTA 1/3")), 15, FLinearColor(0.82f, 0.86f, 0.92f));
			TxtCabeceraTorre->SetJustification(ETextJustify::Center);
			TxtCabeceraTorre->SetShadowColorAndOpacity(FLinearColor::Transparent);
			UVerticalBoxSlot* SV = Torre->AddChildToVerticalBox(TxtCabeceraTorre);
			SV->SetPadding(FMargin(0.f, 5.f, 0.f, 4.f));
			// fila 3: modo de la columna derecha
			UBorder* Modo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Modo->SetBrushColor(FLinearColor(0.07f, 0.085f, 0.13f, 0.95f));
			Modo->SetPadding(FMargin(10.f, 4.f));
			UHorizontalBox* HM = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Modo->SetContent(HM);
			const FLinearColor GrisFlecha(0.45f, 0.5f, 0.6f);
			HM->AddChildToHorizontalBox(Texto(WidgetTree, FText::FromString(TEXT("‹")), 15, GrisFlecha))->SetVerticalAlignment(VAlign_Center);
			UTextBlock* TxtModo = Texto(WidgetTree, FText::FromString(TEXT("INTERVALO CON EL LÍDER")), 13, FLinearColor(0.88f, 0.9f, 0.95f));
			TxtModo->SetJustification(ETextJustify::Center);
			UHorizontalBoxSlot* SMo = HM->AddChildToHorizontalBox(TxtModo);
			SMo->SetSize(ESlateSizeRule::Fill);
			SMo->SetVerticalAlignment(VAlign_Center);
			HM->AddChildToHorizontalBox(Texto(WidgetTree, FText::FromString(TEXT("›")), 15, GrisFlecha))->SetVerticalAlignment(VAlign_Center);
			UVerticalBoxSlot* SM = Torre->AddChildToVerticalBox(Modo);
			SM->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		}
		const float Alto = bPantallaDividida ? 21.f : 25.f;
		const int32 Letra = bPantallaDividida ? 12 : 15;
		for (int32 i = 0; i < FilasMaxTorre; ++i)
		{
			FFilaTorre F;
			F.Fondo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			F.Fondo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
			F.Fondo->SetPadding(FMargin(0.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			F.Fondo->SetContent(H);
			auto Celda = [&](UWidget* W, float Ancho, float IzqPad, bool bLlenar = false)
			{
				USizeBox* Sb = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				if (!bLlenar) { Sb->SetWidthOverride(Ancho); }
				Sb->SetHeightOverride(Alto);
				Sb->SetContent(W);
				UHorizontalBoxSlot* Hs = H->AddChildToHorizontalBox(Sb);
				Hs->SetPadding(FMargin(IzqPad, 0.f, 0.f, 0.f));
				Hs->SetVerticalAlignment(VAlign_Center);
				if (bLlenar) { Hs->SetSize(ESlateSizeRule::Fill); }
			};
			// posicion: numero sin caja (el lider con una pastilla dorada)
			F.CajaPos = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			F.CajaPos->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 3.f));
			F.CajaPos->SetHorizontalAlignment(HAlign_Center);
			F.CajaPos->SetVerticalAlignment(VAlign_Center);
			F.CajaPos->SetPadding(FMargin(0.f));
			F.Pos = Texto(WidgetTree, FText::AsNumber(i + 1), Letra, FLinearColor::White);
			F.Pos->SetFont(EstiloUI::FuenteCifras(Letra));
			F.Pos->SetShadowColorAndOpacity(FLinearColor::Transparent);
			F.CajaPos->SetContent(F.Pos);
			Celda(F.CajaPos, 28.f, 6.f);
			F.Franja = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			F.Franja->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 1.5f));
			Celda(F.Franja, 3.f, 8.f);
			{
				Escuderias::FPiezas Pz;
				UWidget* Em = Escuderias::Crear(WidgetTree, Escuderias::De(TEXT("")), 34.f, Alto - 7.f, Letra - 7, &Pz);
				F.EmblemaFondo = Pz.Fondo;
				F.EmblemaBanda = Pz.Banda;
				F.EmblemaCodigo = Pz.Codigo;
				Celda(Em, 34.f, 7.f);
			}
			F.Nombre = Texto(WidgetTree, FText::GetEmpty(), Letra + 1);
			F.Nombre->SetShadowColorAndOpacity(FLinearColor::Transparent);
			Celda(F.Nombre, 52.f, 9.f);
			F.Dorsal = Texto(WidgetTree, FText::GetEmpty(), Letra - 4, Gris, false);
			F.Dorsal->SetShadowColorAndOpacity(FLinearColor::Transparent);
			Celda(F.Dorsal, 22.f, 0.f);
			F.Diferencia = Texto(WidgetTree, FText::GetEmpty(), Letra, FLinearColor(0.88f, 0.9f, 0.94f), false);
			F.Diferencia->SetJustification(ETextJustify::Right);
			F.Diferencia->SetShadowColorAndOpacity(FLinearColor::Transparent);
			Celda(F.Diferencia, 0.f, 0.f, true);
			USizeBox* Margen = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Margen->SetWidthOverride(10.f);
			H->AddChildToHorizontalBox(Margen);
			UVerticalBoxSlot* Vs = Torre->AddChildToVerticalBox(F.Fondo);
			Vs->SetPadding(FMargin(4.f, 0.f, 4.f, 1.f));
			F.Fondo->SetVisibility(ESlateVisibility::Collapsed);
			WidgetsTorre.Add(F.Fondo);
			FilasTorre.Add(F);
		}
		USizeBox* AnchoT = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		AnchoT->SetWidthOverride(AnchoTorre);
		AnchoT->SetContent(Placa);
		AnchoT->SetVisibility(ESlateVisibility::Collapsed);
		PanelTorre = AnchoT;
		AgregarConMargen(Columna, AnchoT, 12.f, HAlign_Left);
	}
	UVerticalBox* Info = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	TxtVuelta = Texto(WidgetTree, FText::FromString(TEXT("VUELTA 1/3")), 26, Naranja);
	TxtTiempo = Texto(WidgetTree, FormatearTiempo(0.f), 24);
	TxtTiempo->SetFont(EstiloUI::FuenteCifras(26));
	TxtMejor = Texto(WidgetTree, FText::FromString(TEXT("MEJOR  --:--.---")), 14, Gris);
	Info->AddChildToVerticalBox(TxtVuelta);
	{
		// tiempo de vuelta y, a su derecha, el delta en vivo frente a la mejor vuelta
		UHorizontalBox* FilaT = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FilaT->AddChildToHorizontalBox(TxtTiempo)->SetVerticalAlignment(VAlign_Center);
		UBorder* CajaDelta = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		CajaDelta->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
		CajaDelta->SetBrushColor(FLinearColor::Transparent);
		CajaDelta->SetPadding(FMargin(6.f, 1.f));
		TxtDelta = Texto(WidgetTree, FText::GetEmpty(), 15);
		TxtDelta->SetShadowColorAndOpacity(FLinearColor::Transparent);
		CajaDelta->SetContent(TxtDelta);
		FondoDelta = CajaDelta;
		UHorizontalBoxSlot* SD = FilaT->AddChildToHorizontalBox(CajaDelta);
		SD->SetVerticalAlignment(VAlign_Center);
		SD->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		Info->AddChildToVerticalBox(FilaT);
		// tres sectores
		UHorizontalBox* FilaS = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 k = 0; k < 3; ++k)
		{
			USizeBox* Tm = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Tm->SetWidthOverride(82.f);
			Tm->SetHeightOverride(22.f);
			UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
			B->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.08f));
			B->SetHorizontalAlignment(HAlign_Center);
			B->SetVerticalAlignment(VAlign_Center);
			UTextBlock* T = Texto(WidgetTree, FText::FromString(FString::Printf(TEXT("S%d"), k + 1)), 12, Gris);
			T->SetShadowColorAndOpacity(FLinearColor::Transparent);
			B->SetContent(T);
			Tm->SetContent(B);
			UHorizontalBoxSlot* SS = FilaS->AddChildToHorizontalBox(Tm);
			SS->SetPadding(FMargin(0.f, 0.f, k < 2 ? 4.f : 0.f, 0.f));
			CajasSector.Add(B);
			TxtSectores.Add(T);
		}
		UVerticalBoxSlot* SFS = Info->AddChildToVerticalBox(FilaS);
		SFS->SetPadding(FMargin(0.f, 4.f, 0.f, 4.f));
	}
	Info->AddChildToVerticalBox(TxtMejor);
	// reloj del ciclo dia/noche
	TxtReloj = Texto(WidgetTree, FText::GetEmpty(), 16, Gris);
	Info->AddChildToVerticalBox(TxtReloj);
	// posicion en carrera (solo con 2 jugadores)
	TxtPosicion = Texto(WidgetTree, FText::GetEmpty(), 30, Naranja);
	Info->AddChildToVerticalBox(TxtPosicion);
	TxtPosicion->SetVisibility(ESlateVisibility::Collapsed);  // la posicion ya la dice la torre
	{
		UBorder* TarjetaT = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		TarjetaT->SetBrush(EstiloUI::PincelCristal(10.f));
		TarjetaT->SetBrushColor(FLinearColor(0.012f, 0.016f, 0.03f, 0.78f));
		TarjetaT->SetPadding(FMargin(12.f, 8.f, 12.f, 8.f));
		TarjetaT->SetContent(Info);
		Columna->AddChildToVerticalBox(TarjetaT)->SetHorizontalAlignment(HAlign_Left);
	}
	Colocar(Lienzo, Columna, FVector2D(0.f, 0.f), FVector2D(0.f, 0.f), FVector2D(28.f, 24.f));

	// --- Contador de FPS (opcional, pagina GRAFICOS del menu): abajo en el centro
	TxtFPS = Texto(WidgetTree, FText::GetEmpty(), 13, FLinearColor(0.6f, 1.f, 0.7f), false);
	Colocar(Lienzo, TxtFPS, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -6.f));
	TxtFPS->SetVisibility(AjustesGraficos::GetMostrarFPS() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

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

	// --- Arriba a la derecha (solo F1): tarjeta de neumaticos (compuesto, vida, ruedas, proxima parada) y DRS
	{
		auto Pincel = [](float Radio)
		{
			FSlateBrush B;
			B.DrawAs = ESlateBrushDrawType::RoundedBox;
			B.OutlineSettings.CornerRadii = FVector4(Radio, Radio, Radio, Radio);
			B.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			return B;
		};
		auto Caja = [this, &Pincel](float Radio, const FLinearColor& Color, float W, float H, UBorder** Out = nullptr)
		{
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (W > 0.f) { T->SetWidthOverride(W); }
			if (H > 0.f) { T->SetHeightOverride(H); }
			UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			B->SetBrush(Pincel(Radio));
			B->SetBrushColor(Color);
			B->SetPadding(FMargin(0.f));
			B->SetHorizontalAlignment(HAlign_Center);
			B->SetVerticalAlignment(VAlign_Center);
			T->SetContent(B);
			if (Out) { *Out = B; }
			return T;
		};
		const FLinearColor Apagado(1.f, 1.f, 1.f, 0.08f);

		UBorder* Tarjeta = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Tarjeta->SetBrush(EstiloUI::PincelCristal(12.f));
		Tarjeta->SetBrushColor(FLinearColor(0.012f, 0.016f, 0.03f, 0.84f));
		Tarjeta->SetPadding(FMargin(0.f));
		UHorizontalBox* Exterior = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Tarjeta->SetContent(Exterior);
		UBorder* Acento = nullptr;
		Exterior->AddChildToHorizontalBox(Caja(3.f, FLinearColor::Yellow, 5.f, 0.f, &Acento))->SetSize(ESlateSizeRule::Automatic);
		AcentoF1 = Acento;
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBoxSlot* SCol = Exterior->AddChildToHorizontalBox(Col);
		SCol->SetPadding(FMargin(14.f, 12.f, 16.f, 12.f));
		SCol->SetSize(ESlateSizeRule::Fill);

		// fila 1: neumatico dibujado (goma, banda de color, letra), nombre, vida grande y el coche con sus 4 ruedas
		UHorizontalBox* F1Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* Goma = nullptr;
		USizeBox* TamIns = Caja(33.f, FLinearColor(0.05f, 0.05f, 0.06f, 1.f), 66.f, 66.f, &Goma);
		Goma->SetPadding(FMargin(5.f));
		UBorder* Banda = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Banda->SetBrush(Pincel(28.f));
		Banda->SetBrushColor(FLinearColor::Yellow);
		Banda->SetPadding(FMargin(4.f));
		Banda->SetHorizontalAlignment(HAlign_Fill);
		Banda->SetVerticalAlignment(VAlign_Fill);
		UBorder* Interior = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Interior->SetBrush(Pincel(24.f));
		Interior->SetBrushColor(FLinearColor(0.035f, 0.035f, 0.045f, 1.f));
		Interior->SetHorizontalAlignment(HAlign_Center);
		Interior->SetVerticalAlignment(VAlign_Center);
		TxtInsignia = Texto(WidgetTree, FText::FromString(TEXT("M")), 22);
		TxtInsignia->SetFont(EstiloUI::FuenteCifras(22));
		Interior->SetContent(TxtInsignia);
		Banda->SetContent(Interior);
		Goma->SetHorizontalAlignment(HAlign_Fill);
		Goma->SetVerticalAlignment(VAlign_Fill);
		Goma->SetContent(Banda);
		InsigniaComp = Banda;
		F1Fila->AddChildToHorizontalBox(TamIns)->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* Nombre = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Cabecera = Texto(WidgetTree, FText::FromString(TEXT("NEUMÁTICO ACTUAL")), 10, FLinearColor(0.5f, 0.56f, 0.66f), false);
		Cabecera->SetShadowColorAndOpacity(FLinearColor::Transparent);
		TxtNeumatico = Texto(WidgetTree, FText::FromString(TEXT("MEDIO")), 24);
		TxtNeumatico->SetFont(EstiloUI::FuenteCifras(25));
		TxtVida = Texto(WidgetTree, FText::FromString(TEXT("AGARRE 100%")), 12, Gris);
		Nombre->AddChildToVerticalBox(Cabecera);
		Nombre->AddChildToVerticalBox(TxtNeumatico);
		Nombre->AddChildToVerticalBox(TxtVida);
		UHorizontalBoxSlot* SNom = F1Fila->AddChildToHorizontalBox(Nombre);
		SNom->SetPadding(FMargin(12.f, 0.f, 8.f, 0.f));
		SNom->SetVerticalAlignment(VAlign_Center);
		SNom->SetSize(ESlateSizeRule::Fill);
		// vida en grande
		UVerticalBox* VidaCol = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtVidaGrande = Texto(WidgetTree, FText::FromString(TEXT("100%")), 30);
		TxtVidaGrande->SetFont(EstiloUI::FuenteCifras(30));
		TxtVidaGrande->SetJustification(ETextJustify::Right);
		UTextBlock* EtqVida = Texto(WidgetTree, FText::FromString(TEXT("VIDA")), 10, FLinearColor(0.5f, 0.56f, 0.66f), false);
		EtqVida->SetJustification(ETextJustify::Right);
		EtqVida->SetShadowColorAndOpacity(FLinearColor::Transparent);
		VidaCol->AddChildToVerticalBox(EtqVida);
		VidaCol->AddChildToVerticalBox(TxtVidaGrande);
		UHorizontalBoxSlot* SVi = F1Fila->AddChildToHorizontalBox(VidaCol);
		SVi->SetVerticalAlignment(VAlign_Center);
		SVi->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		// mini coche: 2 x 2 ruedas alrededor de un chasis
		UHorizontalBox* Coche = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UVerticalBox* ColI = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UVerticalBox* ColD = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		RuedasMini.SetNum(4);
		for (int32 r = 0; r < 4; ++r)
		{
			UBorder* R = nullptr;
			USizeBox* TR = Caja(3.f, Apagado, 11.f, 18.f, &R);
			RuedasMini[r] = R;
			UVerticalBox* Destino = (r % 2 == 0) ? ColI : ColD;
			UVerticalBoxSlot* SR = Destino->AddChildToVerticalBox(TR);
			SR->SetPadding(FMargin(0.f, r < 2 ? 0.f : 10.f, 0.f, 0.f));
		}
		Coche->AddChildToHorizontalBox(ColI);
		UHorizontalBoxSlot* SChasis = Coche->AddChildToHorizontalBox(Caja(3.f, FLinearColor(0.3f, 0.33f, 0.4f, 0.8f), 7.f, 46.f));
		SChasis->SetPadding(FMargin(3.f, 0.f));
		Coche->AddChildToHorizontalBox(ColD);
		F1Fila->AddChildToHorizontalBox(Coche)->SetVerticalAlignment(VAlign_Center);
		Col->AddChildToVerticalBox(F1Fila);

		// fila 2: barra segmentada de vida
		UHorizontalBox* Barra = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 k = 0; k < 24; ++k)
		{
			UBorder* Sg = nullptr;
			UHorizontalBoxSlot* SS = Barra->AddChildToHorizontalBox(Caja(1.5f, Apagado, 0.f, 6.f, &Sg));
			SS->SetPadding(FMargin(0.f, 0.f, k < 23 ? 2.f : 0.f, 0.f));
			SS->SetSize(ESlateSizeRule::Fill);
			SegDesgaste.Add(Sg);
		}
		UVerticalBoxSlot* SBarra = Col->AddChildToVerticalBox(Barra);
		SBarra->SetPadding(FMargin(0.f, 12.f, 0.f, 12.f));

		// fila 3: compuesto para la proxima parada, como neumaticos pequenos con su tecla debajo
		UHorizontalBox* Prox = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		TxtBoxes = Texto(WidgetTree, FText::FromString(TEXT("PRÓXIMA PARADA")), 12, Gris);
		UHorizontalBoxSlot* SP = Prox->AddChildToHorizontalBox(TxtBoxes);
		SP->SetVerticalAlignment(VAlign_Center);
		SP->SetSize(ESlateSizeRule::Fill);
		static const TCHAR* Letras[] = { TEXT("B"), TEXT("M"), TEXT("D"), TEXT("I"), TEXT("W") };
		for (int32 c = 0; c < 5; ++c)
		{
			UVerticalBox* Pila = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UBorder* Ch = nullptr;
			USizeBox* TC = Caja(13.f, Apagado, 26.f, 26.f, &Ch);
			Ch->SetPadding(FMargin(3.f));
			Ch->SetHorizontalAlignment(HAlign_Fill);
			Ch->SetVerticalAlignment(VAlign_Fill);
			UBorder* Centro = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Centro->SetBrush(Pincel(10.f));
			Centro->SetBrushColor(FLinearColor(0.035f, 0.035f, 0.045f, 1.f));
			Centro->SetHorizontalAlignment(HAlign_Center);
			Centro->SetVerticalAlignment(VAlign_Center);
			UTextBlock* T = Texto(WidgetTree, FText::FromString(Letras[c]), 11);
			T->SetShadowColorAndOpacity(FLinearColor::Transparent);
			Centro->SetContent(T);
			Ch->SetContent(Centro);
			Pila->AddChildToVerticalBox(TC)->SetHorizontalAlignment(HAlign_Center);
			UTextBlock* Tecla = Texto(WidgetTree, FText::AsNumber(c + 1), 9, FLinearColor(0.45f, 0.5f, 0.58f), false);
			Tecla->SetJustification(ETextJustify::Center);
			Tecla->SetShadowColorAndOpacity(FLinearColor::Transparent);
			Pila->AddChildToVerticalBox(Tecla)->SetHorizontalAlignment(HAlign_Center);
			UHorizontalBoxSlot* SC = Prox->AddChildToHorizontalBox(Pila);
			SC->SetPadding(FMargin(6.f, 0.f, 0.f, 0.f));
			ChipsBoxes.Add(Ch);
			TxtChipsBoxes.Add(T);
		}
		Col->AddChildToVerticalBox(Prox);

		// fila 4: DRS
		UBorder* Drs = nullptr;
		USizeBox* TD = Caja(8.f, FLinearColor(0.1f, 0.11f, 0.13f, 1.f), 0.f, 30.f, &Drs);
		Drs->SetPadding(FMargin(12.f, 0.f));
		Drs->SetHorizontalAlignment(HAlign_Fill);
		UHorizontalBox* FilaDrs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		TxtDRS = Texto(WidgetTree, FText::FromString(TEXT("DRS")), 18);
		TxtDRS->SetFont(EstiloUI::FuenteCifras(17));
		UHorizontalBoxSlot* SD1 = FilaDrs->AddChildToHorizontalBox(TxtDRS);
		SD1->SetVerticalAlignment(VAlign_Center);
		SD1->SetSize(ESlateSizeRule::Fill);
		TxtDRSEstado = Texto(WidgetTree, FText::FromString(TEXT("PULSA E")), 12, Gris);
		FilaDrs->AddChildToHorizontalBox(TxtDRSEstado)->SetVerticalAlignment(VAlign_Center);
		Drs->SetContent(FilaDrs);
		FondoDRS = Drs;
		UVerticalBoxSlot* SDrs = Col->AddChildToVerticalBox(TD);
		SDrs->SetPadding(FMargin(0.f, 10.f, 0.f, 0.f));

		USizeBox* Ancho = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		Ancho->SetMinDesiredWidth(370.f);
		Ancho->SetContent(Tarjeta);
		Colocar(Lienzo, Ancho, FVector2D(1.f, 0.f), FVector2D(1.f, 0.f), FVector2D(-34.f, 26.f));
		Ancho->SetVisibility(ESlateVisibility::Collapsed);
		PanelF1 = Ancho;
		TxtDesgaste = TxtVida;
	}

	// --- Efecto DRS: rotulo grande y lineas de velocidad en los bordes
	{
		TxtDRSGrande = Texto(WidgetTree, FText::FromString(TEXT("DRS")), 72, FLinearColor(0.2f, 1.f, 0.45f));
		TxtDRSGrande->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Colocar(Lienzo, TxtDRSGrande, FVector2D(0.5f, 0.68f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		TxtDRSGrande->SetVisibility(ESlateVisibility::Collapsed);
		for (int32 k = 0; k < 22; ++k)
		{
			UBorder* L = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			L->SetBrushColor(FLinearColor(0.85f, 1.f, 0.9f, 0.f));
			L->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
			UCanvasPanelSlot* SL = Lienzo->AddChildToCanvas(L);
			SL->SetSize(FVector2D(3.f, 120.f));
			SL->SetAlignment(FVector2D(0.5f, 0.5f));
			L->SetVisibility(ESlateVisibility::Collapsed);
			LineasVelocidad.Add(L);
			SlotsLineas.Add(SL);
			// angulos repartidos alrededor del centro, evitando arriba y abajo del todo
			const float Ang = (k / 22.f) * 2.f * PI + FMath::FRandRange(-0.08f, 0.08f);
			DatosLineas.Add(FVector2D(Ang, FMath::FRand()));
		}
	}

	// --- Notificaciones del equipo: a la derecha, bajo el panel de neumaticos (a la izquierda tapaban la
	// torre). Cristal translucido con un punto de color; entran deslizando desde el borde.
	{
		const int32 NumToasts = bPantallaDividida ? 2 : 4;
		for (int32 k = 0; k < NumToasts; ++k)
		{
			FToast T;
			T.Caja = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			T.Caja->SetBrush(EstiloUI::PincelCristal(10.f));
			T.Caja->SetBrushColor(EstiloUI::Cristal);
			T.Caja->SetPadding(FMargin(10.f, 8.f, 16.f, 8.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			T.Caja->SetContent(H);
			USizeBox* TI = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			TI->SetWidthOverride(32.f);
			TI->SetHeightOverride(32.f);
			T.Icono = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			T.Icono->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 16.f));
			T.Icono->SetHorizontalAlignment(HAlign_Center);
			T.Icono->SetVerticalAlignment(VAlign_Center);
			T.Icono->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
			T.TxtIcono = Texto(WidgetTree, FText::FromString(TEXT("!")), 12, FLinearColor(0.02f, 0.02f, 0.03f));
			T.Icono->SetContent(T.TxtIcono);
			TI->SetContent(T.Icono);
			H->AddChildToHorizontalBox(TI)->SetVerticalAlignment(VAlign_Center);
			UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			T.Titulo = Texto(WidgetTree, FText::GetEmpty(), 15);
			T.Detalle = Texto(WidgetTree, FText::GetEmpty(), 12, FLinearColor(0.72f, 0.76f, 0.82f), false);
			V->AddChildToVerticalBox(T.Titulo);
			V->AddChildToVerticalBox(T.Detalle);
			UHorizontalBoxSlot* SV = H->AddChildToHorizontalBox(V);
			SV->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			SV->SetVerticalAlignment(VAlign_Center);
			USizeBox* Ancho = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Ancho->SetWidthOverride(340.f);
			Ancho->SetContent(T.Caja);
			Ancho->SetRenderTransformPivot(FVector2D(1.f, 0.f));
			if (bPantallaDividida)
			{
				Ancho->SetRenderScale(FVector2D(0.78f));
			}
			Colocar(Lienzo, Ancho, FVector2D(1.f, bPantallaDividida ? 0.36f : 0.24f), FVector2D(1.f, 0.f),
				FVector2D(-26.f, k * (bPantallaDividida ? 44.f : 58.f)));
			T.Caja->SetVisibility(ESlateVisibility::Collapsed);
			WidgetsToast.Add(T.Caja);
			Toasts.Add(T);
		}
	}

	// --- Abajo a la izquierda: minimapa
	{
		USizeBox* Tam = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
		const bool bDividida = GI && GI->GetNumeroJugadores() > 1;
		Tam->SetWidthOverride(bDividida ? 190.f : 290.f);
		Tam->SetHeightOverride(bDividida ? 190.f : 290.f);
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

	// --- Arriba al centro (debajo del retrovisor): pila de avisos. Banderas, avisos del equipo y la guia
	// de curva van uno debajo de otro, sin taparse.
	{
		UVerticalBox* Pila = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		PilaAvisos = Pila;
		// hueco para el rotulo de banderas, que se crea mas adelante (InsertChildAt solo existe en el editor)
		HuecoBandera = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		UVerticalBoxSlot* SHu = Pila->AddChildToVerticalBox(HuecoBandera);
		SHu->SetHorizontalAlignment(HAlign_Center);
		SHu->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		PanelAlerta = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		PanelAlerta->SetBrush(EstiloUI::PincelCristal(10.f));
		PanelAlerta->SetBrushColor(EstiloUI::Cristal);
		PanelAlerta->SetPadding(FMargin(20.f, 6.f, 20.f, 7.f));
		TxtCurva = Texto(WidgetTree, FText::GetEmpty(), 19, Naranja);
		TxtCurva->SetJustification(ETextJustify::Center);
		PanelAlerta->SetContent(TxtCurva);
		UVerticalBoxSlot* SAl = Pila->AddChildToVerticalBox(PanelAlerta);
		SAl->SetHorizontalAlignment(HAlign_Center);
		SAl->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
		PanelAlerta->SetVisibility(ESlateVisibility::Collapsed);

		// guia de curva: [flechas]  CURVA 5 · 180 m   120 KM/H  /  medidor de frenada  /  estado
		{
			UBorder* Fondo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Fondo->SetBrush(EstiloUI::PincelCristal(10.f));
			Fondo->SetBrushColor(EstiloUI::Cristal);
			Fondo->SetPadding(FMargin(10.f, 7.f, 14.f, 8.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Fondo->SetContent(H);
			// flechas: chevrones ">" de dos trazos; para la izquierda se refleja el grupo entero
			UHorizontalBox* Flechas = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (int32 c = 0; c < 3; ++c)
			{
				USizeBox* SC = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				SC->SetWidthOverride(12.f);
				SC->SetHeightOverride(26.f);
				UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
				for (int32 b = 0; b < 2; ++b)
				{
					UBorder* Trazo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
					Trazo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
					USizeBox* ST = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
					ST->SetWidthOverride(4.f);
					ST->SetHeightOverride(14.f);
					ST->SetContent(Trazo);
					ST->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
					ST->SetRenderTransformAngle(b == 0 ? -45.f : 45.f);
					ST->SetRenderTranslation(FVector2D(0.f, b == 0 ? -4.6f : 4.6f));
					UOverlaySlot* OS = O->AddChildToOverlay(ST);
					OS->SetHorizontalAlignment(HAlign_Center);
					OS->SetVerticalAlignment(VAlign_Center);
					BarrasChevron.Add(Trazo);
				}
				SC->SetContent(O);
				Flechas->AddChildToHorizontalBox(SC);
				ChevronesCurva.Add(SC);
			}
			USizeBox* SI = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			SI->SetWidthOverride(40.f);
			SI->SetHeightOverride(30.f);
			SI->SetContent(Flechas);
			SI->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
			IconoCurva = SI;
			UHorizontalBoxSlot* SSI = H->AddChildToHorizontalBox(SI);
			SSI->SetVerticalAlignment(VAlign_Center);
			SSI->SetPadding(FMargin(0.f, 0.f, 10.f, 0.f));
			// textos + medidor
			UVerticalBox* VC = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UHorizontalBox* Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			TxtCurvaInfo = Texto(WidgetTree, FText::GetEmpty(), 12, FLinearColor(0.75f, 0.79f, 0.85f));
			Fila->AddChildToHorizontalBox(TxtCurvaInfo)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			VC->AddChildToVerticalBox(Fila)->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
			UHorizontalBox* Medidor = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (int32 k = 0; k < 24; ++k)
			{
				UBorder* Seg = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Seg->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 1.5f));
				USizeBox* SS = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				SS->SetHeightOverride(7.f);
				SS->SetContent(Seg);
				UHorizontalBoxSlot* HS = Medidor->AddChildToHorizontalBox(SS);
				HS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				HS->SetPadding(FMargin(k == 0 ? 0.f : 2.f, 0.f, 0.f, 0.f));
				SegmentosFreno.Add(Seg);
			}
			VC->AddChildToVerticalBox(Medidor);
			UHorizontalBoxSlot* SVC = H->AddChildToHorizontalBox(VC);
			SVC->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			SVC->SetVerticalAlignment(VAlign_Center);
			// estado: metros hasta el punto de frenada, FRENA o A FONDO
			USizeBox* SE = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			SE->SetWidthOverride(88.f);
			UVerticalBox* VE = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			TxtCurvaEstado = Texto(WidgetTree, FText::GetEmpty(), 16);
			TxtCurvaEstado->SetJustification(ETextJustify::Right);
			VE->AddChildToVerticalBox(TxtCurvaEstado);
			// velocidad recomendada para la curva (solo si hay que frenar)
			TxtCurvaVel = Texto(WidgetTree, FText::GetEmpty(), 10, FLinearColor(0.75f, 0.79f, 0.85f));
			TxtCurvaVel->SetJustification(ETextJustify::Right);
			VE->AddChildToVerticalBox(TxtCurvaVel);
			SE->SetContent(VE);
			UHorizontalBoxSlot* SSE = H->AddChildToHorizontalBox(SE);
			SSE->SetVerticalAlignment(VAlign_Center);
			SSE->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			USizeBox* Ancho = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			Ancho->SetWidthOverride(360.f);
			Ancho->SetContent(Fondo);
			UVerticalBoxSlot* SCu = Pila->AddChildToVerticalBox(Ancho);
			SCu->SetHorizontalAlignment(HAlign_Center);
			SCu->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
			Ancho->SetVisibility(ESlateVisibility::Collapsed);
			PanelCurva = Ancho;
		}
		if (bPantallaDividida)
		{
			Pila->SetRenderTransformPivot(FVector2D(0.5f, 0.f));
			Pila->SetRenderScale(FVector2D(0.8f));
		}
		SlotAlerta = Colocar(Lienzo, Pila, FVector2D(0.5f, 0.f), FVector2D(0.5f, 0.f), FVector2D(0.f, 30.f));
	}

	// --- Encima del velocimetro: tipo de cambio y luz de cambio
	{
		const UCarreraGameInstance* GIC = GetGameInstance<UCarreraGameInstance>();
		const float Lado = (GIC && GIC->GetNumeroJugadores() > 1) ? 190.f : 270.f;
		TxtCambio = Texto(WidgetTree, FText::GetEmpty(), 18, Gris);
		TxtCambio->SetJustification(ETextJustify::Center);
		TxtCambio->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		Colocar(Lienzo, TxtCambio, FVector2D(1.f, 1.f), FVector2D(0.5f, 1.f), FVector2D(-30.f - Lado * 0.5f, -24.f - Lado - 22.f));
		// tira de luces de cambio (verde, rojo, azul) como en el volante
		UHorizontalBox* Tira = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 k = 0; k < 12; ++k)
		{
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(14.f);
			T->SetHeightOverride(10.f);
			UBorder* L = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			FSlateBrush BL;
			BL.DrawAs = ESlateBrushDrawType::RoundedBox;
			BL.OutlineSettings.CornerRadii = FVector4(3.f, 3.f, 3.f, 3.f);
			BL.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
			L->SetBrush(BL);
			L->SetBrushColor(FLinearColor(0.07f, 0.08f, 0.1f, 0.9f));
			T->SetContent(L);
			UHorizontalBoxSlot* SL = Tira->AddChildToHorizontalBox(T);
			SL->SetPadding(FMargin(k ? 3.f : 0.f, 0.f, 0.f, 0.f));
			LucesCambio.Add(L);
		}
		Colocar(Lienzo, Tira, FVector2D(1.f, 1.f), FVector2D(0.5f, 1.f), FVector2D(-30.f - Lado * 0.5f, -24.f - Lado - 6.f));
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

		// volante: el tablero entre dos empuñaduras; todo el conjunto gira con la direccion
		UHorizontalBox* Volante = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto Empunadura = [&](bool bIzq) -> UWidget*
		{
			UBorder* G = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			G->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 22.f * K, FLinearColor(1.f, 1.f, 1.f, 0.08f), 1.f));
			G->SetBrushColor(FLinearColor(0.05f, 0.05f, 0.06f, 0.96f));
			G->SetPadding(FMargin(0.f, 26.f * K));
			UVerticalBox* Bot = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			const FLinearColor Colores[2] = { bIzq ? FLinearColor(0.f, 0.78f, 1.f) : FLinearColor(1.f, 0.55f, 0.05f), FLinearColor(0.85f, 0.87f, 0.9f) };
			for (int32 b = 0; b < 2; ++b)
			{
				UBorder* Boton = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				Boton->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 8.f * K));
				Boton->SetBrushColor(Colores[b]);
				USizeBox* SB = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
				SB->SetWidthOverride(16.f * K);
				SB->SetHeightOverride(16.f * K);
				SB->SetContent(Boton);
				UVerticalBoxSlot* VS = Bot->AddChildToVerticalBox(SB);
				VS->SetHorizontalAlignment(HAlign_Center);
				VS->SetPadding(FMargin(0.f, b == 0 ? 0.f : 12.f * K, 0.f, 0.f));
			}
			G->SetContent(Bot);
			USizeBox* T = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			T->SetWidthOverride(44.f * K);
			T->SetContent(G);
			return T;
		};
		UHorizontalBoxSlot* SGi = Volante->AddChildToHorizontalBox(Empunadura(true));
		SGi->SetVerticalAlignment(VAlign_Fill);
		SGi->SetPadding(FMargin(0.f, 18.f * K, 0.f, 6.f * K));
		Volante->AddChildToHorizontalBox(PanelAB);
		UHorizontalBoxSlot* SGd = Volante->AddChildToHorizontalBox(Empunadura(false));
		SGd->SetVerticalAlignment(VAlign_Fill);
		SGd->SetPadding(FMargin(0.f, 18.f * K, 0.f, 6.f * K));
		Volante->SetRenderTransformPivot(FVector2D(0.5f, 0.55f));
		Colocar(Lienzo, Volante, FVector2D(0.5f, 1.f), FVector2D(0.5f, 1.f), FVector2D(0.f, -14.f));
		Volante->SetVisibility(ESlateVisibility::Collapsed);
		PanelABordo = Volante;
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

	// --- Parada en boxes interactiva: elegir compuesto y cambiar cada rueda con ESPACIO en la zona verde
	{
		auto Redondo = [this](const FLinearColor& Color, float Radio, const FMargin& Relleno)
		{
			UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Radio));
			B->SetBrushColor(Color);
			B->SetPadding(Relleno);
			return B;
		};
		auto Medida = [this](UWidget* W, float Ancho, float Alto)
		{
			USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
			if (Alto > 0.f) { S->SetHeightOverride(Alto); }
			S->SetContent(W);
			return S;
		};
		const FLinearColor CianP(0.f, 0.78f, 1.f);
		UBorder* Fondo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Fondo->SetBrush(EstiloUI::PincelCristal(14.f));
		Fondo->SetBrushColor(FLinearColor(0.012f, 0.016f, 0.03f, 0.86f));
		Fondo->SetPadding(FMargin(20.f, 14.f));
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Fondo->SetContent(V);

		// cabecera: titulo + cronometro
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UBorder* Acento = Redondo(CianP, 2.f, FMargin(0.f));
			UHorizontalBoxSlot* SA = H->AddChildToHorizontalBox(Medida(Acento, 6.f, 30.f));
			SA->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
			SA->SetVerticalAlignment(VAlign_Center);
			UHorizontalBoxSlot* ST = H->AddChildToHorizontalBox(Texto(WidgetTree, FText::FromString(TEXT("PIT STOP")), 19, CianP));
			ST->SetVerticalAlignment(VAlign_Center);
			ST->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			TxtParadaCrono = Texto(WidgetTree, FText::GetEmpty(), 24);
			H->AddChildToHorizontalBox(TxtParadaCrono)->SetVerticalAlignment(VAlign_Center);
			AgregarConMargen(V, H, 14.f);
		}
		// fase 0: compuestos
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			const TCHAR* Nombres[5] = { TEXT("BLANDO"), TEXT("MEDIO"), TEXT("DURO"), TEXT("INTER"), TEXT("LLUVIA") };
			const TCHAR* Letras[5] = { TEXT("B"), TEXT("M"), TEXT("D"), TEXT("I"), TEXT("W") };
			for (int32 c = 0; c < 5; ++c)
			{
				// tarjeta: neumatico dibujado (goma, banda del color del compuesto y letra), nombre y tecla
				UBorder* Tile = Redondo(FLinearColor(1.f, 1.f, 1.f, 0.05f), 10.f, FMargin(4.f, 8.f));
				UVerticalBox* Pila = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
				UBorder* Goma = Redondo(FLinearColor(0.04f, 0.04f, 0.05f, 1.f), 21.f, FMargin(3.f));
				UBorder* Anillo = Redondo(FLinearColor::White, 18.f, FMargin(4.f));
				UBorder* Centro = Redondo(FLinearColor(0.035f, 0.035f, 0.045f, 1.f), 14.f, FMargin(0.f));
				Centro->SetHorizontalAlignment(HAlign_Center);
				Centro->SetVerticalAlignment(VAlign_Center);
				UTextBlock* L = Texto(WidgetTree, FText::FromString(Letras[c]), 15);
				L->SetFont(EstiloUI::FuenteCifras(15));
				L->SetShadowColorAndOpacity(FLinearColor::Transparent);
				Centro->SetContent(L);
				Anillo->SetContent(Centro);
				Goma->SetContent(Anillo);
				Pila->AddChildToVerticalBox(Medida(Goma, 42.f, 42.f))->SetHorizontalAlignment(HAlign_Center);
				UTextBlock* T = Texto(WidgetTree, FText::FromString(Nombres[c]), 13);
				T->SetJustification(ETextJustify::Center);
				T->SetShadowColorAndOpacity(FLinearColor::Transparent);
				UVerticalBoxSlot* ST = Pila->AddChildToVerticalBox(T);
				ST->SetHorizontalAlignment(HAlign_Center);
				ST->SetPadding(FMargin(0.f, 5.f, 0.f, 0.f));
				UTextBlock* Tecla = Texto(WidgetTree, FText::FromString(FString::Printf(TEXT("TECLA %d"), c + 1)), 9, FLinearColor(0.45f, 0.5f, 0.58f), false);
				Tecla->SetShadowColorAndOpacity(FLinearColor::Transparent);
				Pila->AddChildToVerticalBox(Tecla)->SetHorizontalAlignment(HAlign_Center);
				Tile->SetContent(Pila);
				Tile->SetHorizontalAlignment(HAlign_Center);
				AnillosCompuesto.Add(Anillo);
				TxtCompuestoParada.Add(T);
				UHorizontalBoxSlot* S = H->AddChildToHorizontalBox(Tile);
				S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				S->SetPadding(FMargin(c == 0 ? 0.f : 6.f, 0.f, 0.f, 0.f));
				TilesCompuesto.Add(Tile);
			}
			FilaCompuestos = H;
			AgregarConMargen(V, H, 12.f);
		}
		// fase 1: las 4 ruedas colocadas como en el coche (delante arriba)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			TilesRueda.SetNum(4);
			TxtTilesRueda.SetNum(4);
			const TCHAR* Etiquetas[4] = { TEXT("DEL. IZQ."), TEXT("DEL. DER."), TEXT("TRAS. IZQ."), TEXT("TRAS. DER.") };
			auto ColRuedas = [&](int32 Arriba, int32 Abajo)
			{
				UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
				for (int32 k : { Arriba, Abajo })
				{
					UBorder* Tile = Redondo(FLinearColor(1.f, 1.f, 1.f, 0.06f), 8.f, FMargin(8.f, 6.f));
					UTextBlock* T = Texto(WidgetTree, FText::FromString(Etiquetas[k]), 13);
					T->SetJustification(ETextJustify::Center);
					Tile->SetContent(T);
					Tile->SetHorizontalAlignment(HAlign_Center);
					Tile->SetVerticalAlignment(VAlign_Center);
					AgregarConMargen(Col, Medida(Tile, 150.f, 36.f), k == Arriba ? 6.f : 0.f);
					TilesRueda[k] = Tile;
					TxtTilesRueda[k] = T;
				}
				return Col;
			};
			UHorizontalBoxSlot* S1 = H->AddChildToHorizontalBox(ColRuedas(0, 2));
			S1->SetVerticalAlignment(VAlign_Center);
			// silueta sencilla del coche entre las ruedas
			UBorder* Chasis = Redondo(FLinearColor(1.f, 1.f, 1.f, 0.14f), 14.f, FMargin(0.f));
			USizeBox* MChasis = Medida(Chasis, 40.f, 78.f);
			ChasisParada = MChasis;
			UHorizontalBoxSlot* S2 = H->AddChildToHorizontalBox(MChasis);
			S2->SetPadding(FMargin(18.f, 0.f));
			S2->SetVerticalAlignment(VAlign_Center);
			S2->SetHorizontalAlignment(HAlign_Center);
			S2->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			UHorizontalBoxSlot* S3 = H->AddChildToHorizontalBox(ColRuedas(1, 3));
			S3->SetVerticalAlignment(VAlign_Center);
			FilaRuedas = H;
			AgregarConMargen(V, H, 12.f);
		}
		// barra de tiempo con zona verde y marcador
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			constexpr int32 NumSeg = 48;
			for (int32 k = 0; k < NumSeg; ++k)
			{
				UBorder* Seg = Redondo(FLinearColor(1.f, 1.f, 1.f, 0.08f), 1.f, FMargin(0.f));
				UHorizontalBoxSlot* S = H->AddChildToHorizontalBox(Medida(Seg, 0.f, 18.f));
				S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				S->SetPadding(FMargin(k == 0 ? 0.f : 2.f, 0.f, 0.f, 0.f));
				SegmentosParada.Add(Seg);
			}
			BarraParada = H;
			AgregarConMargen(V, H, 12.f);
		}
		TxtParadaInstruccion = Texto(WidgetTree, FText::GetEmpty(), 14, Gris);
		TxtParadaInstruccion->SetJustification(ETextJustify::Center);
		AgregarConMargen(V, TxtParadaInstruccion, 6.f, HAlign_Center);
		TxtParadaComentario = Texto(WidgetTree, FText::GetEmpty(), 24);
		TxtParadaComentario->SetJustification(ETextJustify::Center);
		AgregarConMargen(V, TxtParadaComentario, 0.f, HAlign_Center);

		USizeBox* Ancho = Medida(Fondo, 540.f, 0.f);
		Colocar(Lienzo, Ancho, FVector2D(0.5f, 0.985f), FVector2D(0.5f, 1.f), FVector2D::ZeroVector);
		// en pantalla dividida: mas pequeno y sin el dibujo de las ruedas (ver ActualizarPanelParada)
		if (bPantallaDividida)
		{
			Ancho->SetRenderTransformPivot(FVector2D(0.5f, 1.f));
			Ancho->SetRenderScale(FVector2D(0.7f));
		}
		Ancho->SetVisibility(ESlateVisibility::Collapsed);
		PanelParada = Ancho;

		// ficha del compuesto: descripcion, barras de agarre / duracion y vida estimada
		{
			UBorder* Ficha = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Ficha->SetBrush(EstiloUI::PincelCristal(14.f));
			Ficha->SetBrushColor(FLinearColor(0.012f, 0.016f, 0.03f, 0.86f));
			Ficha->SetPadding(FMargin(16.f, 12.f));
			UVerticalBox* VF = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Ficha->SetContent(VF);
			{
				UHorizontalBox* Cab = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				PuntoFicha = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				PuntoFicha->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 8.f));
				UHorizontalBoxSlot* SP = Cab->AddChildToHorizontalBox(Medida(PuntoFicha, 16.f, 16.f));
				SP->SetVerticalAlignment(VAlign_Center);
				SP->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
				TxtFichaNombre = Texto(WidgetTree, FText::GetEmpty(), 17);
				UHorizontalBoxSlot* SN = Cab->AddChildToHorizontalBox(TxtFichaNombre);
				SN->SetVerticalAlignment(VAlign_Center);
				SN->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				// arriba: la rueda 3D girando a la izquierda y nombre / tipo / apto a la derecha
				UHorizontalBox* Arriba = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				UBorder* MarcoRueda = Redondo(FLinearColor(0.f, 0.f, 0.f, 0.55f), 10.f, FMargin(2.f));
				ImgFichaRueda = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				MarcoRueda->SetContent(ImgFichaRueda);
				UHorizontalBoxSlot* SR = Arriba->AddChildToHorizontalBox(Medida(MarcoRueda, 112.f, 112.f));
				SR->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
				SR->SetVerticalAlignment(VAlign_Center);
				UVerticalBox* Datos = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
				AgregarConMargen(Datos, Cab, 6.f);
				TxtFichaTipo = Texto(WidgetTree, FText::GetEmpty(), 11, FLinearColor(0.6f, 0.66f, 0.74f), false);
				TxtFichaTipo->SetAutoWrapText(true);
				AgregarConMargen(Datos, TxtFichaTipo, 6.f);
				TxtFichaApto = Texto(WidgetTree, FText::GetEmpty(), 11);
				AgregarConMargen(Datos, TxtFichaApto, 0.f);
				UHorizontalBoxSlot* SD = Arriba->AddChildToHorizontalBox(Datos);
				SD->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				SD->SetVerticalAlignment(VAlign_Center);
				AgregarConMargen(VF, Arriba, 10.f);
			}
			TxtFichaDesc = Texto(WidgetTree, FText::GetEmpty(), 12, FLinearColor(0.86f, 0.88f, 0.92f), false);
			TxtFichaDesc->SetAutoWrapText(true);
			AgregarConMargen(VF, TxtFichaDesc, 10.f);
			for (int32 b = 0; b < 3; ++b)
			{
				UHorizontalBox* Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				UTextBlock* Et = Texto(WidgetTree, FText::GetEmpty(), 10, FLinearColor(0.6f, 0.66f, 0.74f));
				UHorizontalBoxSlot* SE = Fila->AddChildToHorizontalBox(Medida(Et, 104.f, 0.f));
				SE->SetVerticalAlignment(VAlign_Center);
				TxtFichaEtiqueta.Add(Et);
				UHorizontalBox* Barra = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				for (int32 k = 0; k < 10; ++k)
				{
					UBorder* Seg = Redondo(FLinearColor(1.f, 1.f, 1.f, 0.1f), 1.5f, FMargin(0.f));
					UHorizontalBoxSlot* SS = Barra->AddChildToHorizontalBox(Medida(Seg, 0.f, 8.f));
					SS->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
					SS->SetPadding(FMargin(k == 0 ? 0.f : 2.f, 0.f, 0.f, 0.f));
					SegmentosFicha.Add(Seg);
				}
				UHorizontalBoxSlot* SB = Fila->AddChildToHorizontalBox(Barra);
				SB->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
				SB->SetVerticalAlignment(VAlign_Center);
				UTextBlock* Va = Texto(WidgetTree, FText::GetEmpty(), 11);
				Va->SetJustification(ETextJustify::Right);
				UHorizontalBoxSlot* SV = Fila->AddChildToHorizontalBox(Medida(Va, 44.f, 0.f));
				SV->SetVerticalAlignment(VAlign_Center);
				TxtFichaValor.Add(Va);
				AgregarConMargen(VF, Fila, 6.f);
			}
			TxtFichaVida = Texto(WidgetTree, FText::GetEmpty(), 12);
			AgregarConMargen(VF, TxtFichaVida, 0.f);
			USizeBox* AnchoFicha = Medida(Ficha, 340.f, 0.f);
			// a la derecha del panel de la parada, alineada abajo con el
			Colocar(Lienzo, AnchoFicha, FVector2D(0.5f, 0.985f), FVector2D(0.f, 1.f), FVector2D(270.f + 12.f, 0.f));
			AnchoFicha->SetVisibility(ESlateVisibility::Collapsed);
			FichaNeumatico = AnchoFicha;
		}
	}

	// --- Menu de pausa: columna oscura a la izquierda con la marca, el estado de la carrera y las opciones
	{
		auto Medida = [this](UWidget* W, float Ancho, float Alto)
		{
			USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
			if (Alto > 0.f) { S->SetHeightOverride(Alto); }
			S->SetContent(W);
			return S;
		};
		UCanvasPanel* Capa = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		UCanvasPanelSlot* SCapa = Lienzo->AddChildToCanvas(Capa);
		SCapa->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		SCapa->SetOffsets(FMargin(0.f));
		// velo: mas oscuro a la izquierda (degradado en franjas) para leer el menu sobre la pista
		for (int32 i = 0; i < 16; ++i)
		{
			UBorder* Velo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Velo->SetBrushColor(FLinearColor(0.f, 0.004f, 0.01f, i == 0 ? 0.5f : 0.07f));
			Velo->SetVisibility(ESlateVisibility::HitTestInvisible);
			UCanvasPanelSlot* SV = Capa->AddChildToCanvas(Velo);
			SV->SetAnchors(FAnchors(0.f, 0.f, i == 0 ? 1.f : 0.f, 1.f));
			SV->SetOffsets(FMargin(0.f, 0.f, i == 0 ? 0.f : 900.f - i * 40.f, 0.f));
		}
		UVerticalBox* Col = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		{
			UHorizontalBox* Marca = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UBorder* Tajo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Tajo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
			Tajo->SetBrushColor(RojoCarrera);
			Tajo->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(1.f, 1.f), FVector2D(-0.3f, 0.f), 0.f));
			UHorizontalBoxSlot* ST = Marca->AddChildToHorizontalBox(Medida(Tajo, 16.f, 66.f));
			ST->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
			ST->SetVerticalAlignment(VAlign_Center);
			UVerticalBox* VT = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock* Et = Texto(WidgetTree, FText::FromString(TEXT("GRAN PREMIO  ·  CARRERA DETENIDA")), 13, RojoCarrera);
			Et->SetShadowColorAndOpacity(FLinearColor::Transparent);
			VT->AddChildToVerticalBox(Et);
			UTextBlock* Ti = Texto(WidgetTree, FText::FromString(TEXT("PAUSA")), 60, Blanco);
			Ti->SetFont(FuenteCifras(60));
			Ti->SetShadowColorAndOpacity(FLinearColor::Transparent);
			VT->AddChildToVerticalBox(Ti);
			Marca->AddChildToHorizontalBox(VT)->SetVerticalAlignment(VAlign_Center);
			AgregarConMargen(Col, Marca, 6.f);
			TxtPausaInfo = Texto(WidgetTree, FText::GetEmpty(), 15, GrisClaro, false);
			TxtPausaInfo->SetShadowColorAndOpacity(FLinearColor::Transparent);
			AgregarConMargen(Col, TxtPausaInfo, 34.f);
		}
		const TCHAR* Titulos[5] = { TEXT("CONTINUAR"), TEXT("AJUSTES"), TEXT("CONTROLES"), TEXT("REINICIAR CARRERA"), TEXT("MENÚ PRINCIPAL") };
		const TCHAR* Subs[5] = { TEXT("Vuelve a la pista donde lo dejaste"), TEXT("Gráficos, sonido y accesibilidad"),
			TEXT("Teclado y mando: qué hace cada botón"), TEXT("Empieza otra vez desde la parrilla"), TEXT("Abandona la carrera") };
		for (int32 k = 0; k < 5; ++k)
		{
			EstiloUI::FElementoMenu E = EstiloUI::ElementoMenu(WidgetTree, k + 1, Titulos[k], Subs[k], 420.f, 24);
			switch (k)
			{
			case 0: E.Boton->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarContinuar); break;
			case 1: E.Boton->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarAjustes); break;
			case 2: E.Boton->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarControles); break;
			case 3: E.Boton->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarReiniciar); break;
			default: E.Boton->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarMenu); break;
			}
			AgregarConMargen(Col, E.Boton, k == 0 ? 14.f : 6.f);
			ElementosPausa.Add(E);
		}
		// pie: teclas
		{
			UHorizontalBox* Pie = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			auto Tecla = [this, Pie](const TCHAR* T, const TCHAR* Que)
			{
				UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
				B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 4.f));
				B->SetBrushColor(FLinearColor(0.88f, 0.9f, 0.94f, 0.95f));
				B->SetPadding(FMargin(7.f, 1.f));
				UTextBlock* TT = Texto(WidgetTree, FText::FromString(T), 11, TextoOscuro);
				TT->SetShadowColorAndOpacity(FLinearColor::Transparent);
				B->SetContent(TT);
				Pie->AddChildToHorizontalBox(B)->SetVerticalAlignment(VAlign_Center);
				UTextBlock* Q = Texto(WidgetTree, FText::FromString(Que), 12, GrisClaro);
				Q->SetShadowColorAndOpacity(FLinearColor::Transparent);
				UHorizontalBoxSlot* SQ = Pie->AddChildToHorizontalBox(Q);
				SQ->SetPadding(FMargin(6.f, 0.f, 18.f, 0.f));
				SQ->SetVerticalAlignment(VAlign_Center);
			};
			Tecla(TEXT("W / S"), TEXT("ELEGIR"));
			Tecla(TEXT("ENTER"), TEXT("ACEPTAR"));
			Tecla(TEXT("ESC"), TEXT("CONTINUAR"));
			AgregarConMargen(Col, Pie, 0.f);
		}
		UCanvasPanelSlot* SC = Capa->AddChildToCanvas(Col);
		SC->SetAnchors(FAnchors(0.f, 0.5f));
		SC->SetAlignment(FVector2D(0.f, 0.5f));
		SC->SetPosition(FVector2D(80.f, 0.f));
		SC->SetAutoSize(true);
		ColumnaPausa = Col;
		Capa->SetVisibility(ESlateVisibility::Collapsed);
		PanelPausa = Capa;
	}

	// --- Animacion de fin de carrera: capa a pantalla completa por debajo del panel de resultados
	{
		UCanvasPanel* Capa = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		UCanvasPanelSlot* SC = Lienzo->AddChildToCanvas(Capa);
		SC->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		SC->SetOffsets(FMargin(0.f));
		auto PantallaCompleta = [Capa](UWidget* W)
		{
			UCanvasPanelSlot* S = Capa->AddChildToCanvas(W);
			S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
			S->SetOffsets(FMargin(0.f));
			return S;
		};
		VeloFinal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		VeloFinal->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.f));
		PantallaCompleta(VeloFinal);

		// tiras de bandera a cuadros que se desplazan por encima y por debajo de la franja
		for (int32 t = 0; t < 2; ++t)
		{
			UVerticalBox* Tira = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			for (int32 Fila = 0; Fila < 2; ++Fila)
			{
				UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				for (int32 k = 0; k < 150; ++k)
				{
					USizeBox* Cuadro = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
					Cuadro->SetWidthOverride(22.f);
					Cuadro->SetHeightOverride(22.f);
					UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
					B->SetBrushColor((k + Fila) % 2 ? FLinearColor(0.02f, 0.02f, 0.02f, 0.95f) : FLinearColor(0.95f, 0.95f, 0.95f, 0.95f));
					Cuadro->SetContent(B);
					H->AddChildToHorizontalBox(Cuadro);
				}
				Tira->AddChildToVerticalBox(H);
			}
			UCanvasPanelSlot* ST = Capa->AddChildToCanvas(Tira);
			ST->SetAnchors(FAnchors(0.f, 0.5f));
			ST->SetAlignment(FVector2D(0.f, 0.5f));
			ST->SetAutoSize(true);
			ST->SetPosition(FVector2D(-60.f, t == 0 ? -138.f : 138.f));
			TirasMeta.Add(Tira);
		}

		// franja central con la posicion gigante y el titulo
		FranjaFinal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		FranjaFinal->SetPadding(FMargin(40.f, 10.f));
		FranjaFinal->SetHorizontalAlignment(HAlign_Center);
		FranjaFinal->SetVerticalAlignment(VAlign_Center);
		UHorizontalBox* Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FranjaFinal->SetContent(Fila);
		TxtFinalPos = Texto(WidgetTree, FText::FromString(TEXT("P1")), 120, Blanco);
		TxtFinalPos->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
		UHorizontalBoxSlot* SP = Fila->AddChildToHorizontalBox(TxtFinalPos);
		SP->SetVerticalAlignment(VAlign_Center);
		SP->SetPadding(FMargin(0.f, 0.f, 36.f, 0.f));
		UVerticalBox* Textos = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtFinalTitulo = Texto(WidgetTree, FText::FromString(TEXT("¡VICTORIA!")), 64, Blanco);
		TxtFinalSub = Texto(WidgetTree, FText::GetEmpty(), 24, Blanco, false);
		Textos->AddChildToVerticalBox(TxtFinalTitulo);
		Textos->AddChildToVerticalBox(TxtFinalSub);
		UHorizontalBoxSlot* STx = Fila->AddChildToHorizontalBox(Textos);
		STx->SetVerticalAlignment(VAlign_Center);
		SlotFranjaFinal = Capa->AddChildToCanvas(FranjaFinal);
		SlotFranjaFinal->SetAnchors(FAnchors(0.f, 0.5f, 1.f, 0.5f));
		SlotFranjaFinal->SetAlignment(FVector2D(0.5f, 0.5f));
		SlotFranjaFinal->SetOffsets(FMargin(0.f, 0.f, 0.f, 230.f));
		FranjaFinal->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));

		// confeti
		for (int32 k = 0; k < 140; ++k)
		{
			UBorder* P = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			P->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
			UCanvasPanelSlot* S = Capa->AddChildToCanvas(P);
			S->SetSize(FVector2D(k % 3 == 0 ? 8.f : 12.f, k % 3 == 0 ? 8.f : 20.f));
			Confeti.Add(P);
			SlotsConfeti.Add(S);
		}

		DestelloFinal = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		DestelloFinal->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.f));
		PantallaCompleta(DestelloFinal);

		Capa->SetVisibility(ESlateVisibility::Collapsed);
		CapaFinal = Capa;
	}

	// --- Pantalla final (estilo del menu principal)
	{
		auto Medida = [this](UWidget* W, float Ancho, float Alto)
		{
			USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
			if (Alto > 0.f) { S->SetHeightOverride(Alto); }
			S->SetContent(W);
			return S;
		};
		UVerticalBox* Caja = nullptr;
		UTextBlock* TituloTmp = nullptr;
		UTextBlock* BotonTmp = nullptr;
		UWidget* Tarjeta = EstiloUI::TarjetaMenu(WidgetTree, TEXT("GRAN PREMIO  ·  FIN DE SESIÓN"), TEXT("RESULTADOS"), 560.f, Caja, &TituloTmp);
		TxtTituloResultados = TituloTmp;
		UBorder* Tabla = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Tabla->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 10.f));
		Tabla->SetBrushColor(FLinearColor(0.055f, 0.06f, 0.08f, 0.9f));
		Tabla->SetPadding(FMargin(20.f, 14.f));
		TxtResultados = Texto(WidgetTree, FText::GetEmpty(), 19, Blanco, false);
		TxtResultados->SetJustification(ETextJustify::Left);
		Tabla->SetContent(TxtResultados);
		AgregarConMargen(Caja, Tabla, 20.f);
		UButton* BRepetir = Boton(WidgetTree, FText::FromString(TEXT("CORRER OTRA VEZ")), 24, true, &BotonTmp);
		TxtBotonSiguiente = BotonTmp;
		UButton* BMenu = EstiloUI::BotonMenu(WidgetTree, FText::FromString(TEXT("MENÚ PRINCIPAL")), 20);
		UButton* BRep = EstiloUI::BotonMenu(WidgetTree, FText::FromString(TEXT("\u25B6  VER REPETICIÓN")), 20);
		AgregarConMargen(Caja, Medida(BRepetir, 0.f, 58.f), 10.f);
		BotonRepeticion = Medida(BRep, 0.f, 48.f);
		AgregarConMargen(Caja, BotonRepeticion, 10.f);
		AgregarConMargen(Caja, Medida(BMenu, 0.f, 48.f), 0.f);
		BRepetir->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarSiguiente);
		BRep->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarRepeticion);
		BMenu->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarMenu);
		// la repeticion solo con un jugador (la realiza la camara del primero)
		if (bPantallaDividida)
		{
			BotonRepeticion->SetVisibility(ESlateVisibility::Collapsed);
		}
		Colocar(Lienzo, Tarjeta, FVector2D(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FVector2D::ZeroVector);
		Tarjeta->SetVisibility(ESlateVisibility::Collapsed);
		PanelFinal = Tarjeta;
	}

	// --- Banderas: rotulo arriba en el centro, debajo del retrovisor
	{
		UBorder* PanelB = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		PanelB->SetBrush(EstiloUI::PincelCristal(10.f));
		PanelB->SetBrushColor(EstiloUI::Cristal);
		PanelB->SetPadding(FMargin(0.f));
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* Franja = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Franja->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 8.f));
		USizeBox* SFr = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SFr->SetWidthOverride(16.f);
		SFr->SetContent(Franja);
		H->AddChildToHorizontalBox(SFr)->SetVerticalAlignment(VAlign_Fill);
		auto Medida = [this](UWidget* W, float Ancho, float Alto)
		{
			USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
			if (Alto > 0.f) { S->SetHeightOverride(Alto); }
			S->SetContent(W);
			return S;
		};
		// insignia cuadrada con el codigo (SC, !, GO)
		InsigniaBandera = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		InsigniaBandera->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 9.f));
		InsigniaBandera->SetHorizontalAlignment(HAlign_Center);
		InsigniaBandera->SetVerticalAlignment(VAlign_Center);
		TxtInsigniaBandera = Texto(WidgetTree, FText::GetEmpty(), 22, FLinearColor(0.03f, 0.03f, 0.04f));
		InsigniaBandera->SetContent(TxtInsigniaBandera);
		UHorizontalBoxSlot* SIn = H->AddChildToHorizontalBox(Medida(InsigniaBandera, 58.f, 58.f));
		SIn->SetPadding(FMargin(14.f, 10.f, 0.f, 10.f));
		SIn->SetVerticalAlignment(VAlign_Center);
		UVerticalBox* VT = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtBandera = Texto(WidgetTree, FText::GetEmpty(), 24);
		TxtBandera->SetFont([&]{ FSlateFontInfo F = TxtBandera->GetFont(); F.LetterSpacing = 120; return F; }());
		TxtBanderaDetalle = Texto(WidgetTree, FText::GetEmpty(), 13, FLinearColor(0.8f, 0.82f, 0.86f));
		TxtBanderaInfo = Texto(WidgetTree, FText::GetEmpty(), 12, FLinearColor(0.62f, 0.68f, 0.76f));
		VT->AddChildToVerticalBox(TxtBandera);
		VT->AddChildToVerticalBox(TxtBanderaDetalle);
		AgregarConMargen(VT, TxtBanderaInfo, 0.f);
		UHorizontalBoxSlot* SV = H->AddChildToHorizontalBox(VT);
		SV->SetPadding(FMargin(14.f, 8.f, 22.f, 10.f));
		SV->SetVerticalAlignment(VAlign_Center);
		// franja de aviso a rayas encima del rotulo (solo con safety car)
		UVerticalBox* Todo = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		RayasBandera = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 k = 0; k < 18; ++k)
		{
			UBorder* Raya = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
			Raya->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 1.f));
			Raya->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(1.f, 1.f), FVector2D(-35.f, 0.f), 0.f));
			UHorizontalBoxSlot* SRa = RayasBandera->AddChildToHorizontalBox(Medida(Raya, 0.f, 6.f));
			SRa->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			SRa->SetPadding(FMargin(k == 0 ? 10.f : 3.f, 0.f, k == 17 ? 10.f : 0.f, 0.f));
			Rayas.Add(Raya);
		}
		AgregarConMargen(Todo, RayasBandera, 0.f);
		Todo->AddChildToVerticalBox(H);
		PanelB->SetContent(Todo);
		FranjaBandera = Franja;
		PanelBandera = PanelB;
		// primero de la pila de avisos (encima del aviso del equipo y de la guia de curva)
		HuecoBandera->SetContent(PanelB);
		PanelB->SetVisibility(ESlateVisibility::Collapsed);
	}

	// --- Repeticion: rotulo "REPETICION" arriba a la izquierda, barra de progreso y botones abajo
	{
		UCanvasPanel* Capa = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
		UCanvasPanelSlot* SCapa = Lienzo->AddChildToCanvas(Capa);
		SCapa->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		SCapa->SetOffsets(FMargin(0.f));
		// rotulo
		UBorder* Rotulo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Rotulo->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 10.f));
		Rotulo->SetBrushColor(EstiloUI::TarjetaColor);
		Rotulo->SetPadding(FMargin(16.f, 10.f, 20.f, 12.f));
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* Punto = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Punto->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 7.f));
		Punto->SetBrushColor(FLinearColor(1.f, 0.1f, 0.12f));
		USizeBox* SPunto = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		SPunto->SetWidthOverride(14.f);
		SPunto->SetHeightOverride(14.f);
		SPunto->SetContent(Punto);
		PuntoRep = Punto;
		UHorizontalBoxSlot* SP = H->AddChildToHorizontalBox(SPunto);
		SP->SetVerticalAlignment(VAlign_Center);
		SP->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		UVerticalBox* VT = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		VT->AddChildToVerticalBox(Texto(WidgetTree, FText::FromString(TEXT("REPETICIÓN")), 26));
		TxtPlanoRep = Texto(WidgetTree, FText::GetEmpty(), 13, EstiloUI::Cian);
		VT->AddChildToVerticalBox(TxtPlanoRep);
		H->AddChildToHorizontalBox(VT)->SetVerticalAlignment(VAlign_Center);
		Rotulo->SetContent(H);
		UCanvasPanelSlot* SR = Capa->AddChildToCanvas(Rotulo);
		SR->SetAutoSize(true);
		SR->SetPosition(FVector2D(36.f, 32.f));
		// piloto seguido
		TxtFocoRep = Texto(WidgetTree, FText::GetEmpty(), 22);
		TxtFocoRep->SetShadowOffset(FVector2D(1.f, 2.f));
		TxtFocoRep->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.7f));
		UCanvasPanelSlot* SF = Capa->AddChildToCanvas(TxtFocoRep);
		SF->SetAutoSize(true);
		SF->SetAnchors(FAnchors(0.5f, 1.f));
		SF->SetAlignment(FVector2D(0.5f, 1.f));
		SF->SetPosition(FVector2D(0.f, -118.f));
		// barra de progreso
		UBorder* Fondo = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Fondo->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.15f));
		UCanvasPanelSlot* SB = Capa->AddChildToCanvas(Fondo);
		SB->SetAnchors(FAnchors(0.f, 1.f, 1.f, 1.f));
		SB->SetOffsets(FMargin(36.f, -96.f, 36.f, 4.f));
		UBorder* Relleno = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		Relleno->SetBrushColor(EstiloUI::Cian);
		SlotBarraRep = Capa->AddChildToCanvas(Relleno);
		SlotBarraRep->SetAnchors(FAnchors(0.f, 1.f));
		SlotBarraRep->SetPosition(FVector2D(36.f, -96.f));
		SlotBarraRep->SetSize(FVector2D(0.f, 4.f));
		// botones
		UHorizontalBox* Botones = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto Agregar = [&](const TCHAR* Txt, float Ancho)
		{
			UButton* B = EstiloUI::BotonMenu(WidgetTree, FText::FromString(Txt), 17);
			USizeBox* S = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
			S->SetWidthOverride(Ancho);
			S->SetHeightOverride(46.f);
			S->SetContent(B);
			Botones->AddChildToHorizontalBox(S)->SetPadding(FMargin(6.f, 0.f));
			return B;
		};
		Agregar(TEXT("\u2039  COCHE ANTERIOR"), 230.f)->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarCocheAnterior);
		Agregar(TEXT("COCHE SIGUIENTE  \u203A"), 230.f)->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarCocheSiguiente);
		Agregar(TEXT("SALIR DE LA REPETICIÓN"), 280.f)->OnClicked.AddDynamic(this, &UHUDCarreraWidget::AlPulsarSalirRepeticion);
		UCanvasPanelSlot* SBo = Capa->AddChildToCanvas(Botones);
		SBo->SetAutoSize(true);
		SBo->SetAnchors(FAnchors(0.5f, 1.f));
		SBo->SetAlignment(FVector2D(0.5f, 1.f));
		SBo->SetPosition(FVector2D(0.f, -30.f));
		Capa->SetVisibility(ESlateVisibility::Collapsed);
		PanelRepeticion = Capa;
	}
}

void UHUDCarreraWidget::ActualizarPanelParada(ACocheF1* F1)
{
	const bool bVer = F1 && F1->IsParadaInteractiva();
	PanelParada->SetVisibility(bVer ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (!bVer)
	{
		return;
	}
	const float Ahora = GetWorld()->GetTimeSeconds();
	const int32 Fase = F1->GetFaseParada();
	const FLinearColor Verde(0.1f, 0.9f, 0.35f);
	const FLinearColor Ambar(1.f, 0.6f, 0.05f);
	const FLinearColor CianP(0.f, 0.78f, 1.f);
	TxtParadaCrono->SetText(FText::FromString(FString::Printf(TEXT("%.1f s"), F1->GetCronoParada())));

	// compuestos
	FilaCompuestos->SetVisibility(Fase == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	for (int32 c = 0; c < TilesCompuesto.Num(); ++c)
	{
		const bool bElegido = static_cast<int32>(F1->GetNeumaticoBoxes()) == c;
		const FLinearColor Col = ACocheF1::ColorNeumatico(static_cast<ENeumaticoF1>(c));
		// elegido: tarjeta teñida y neumatico a todo color; el resto, apagado
		TilesCompuesto[c]->SetBrushColor(bElegido ? Col * FLinearColor(1.f, 1.f, 1.f, 0.22f) : FLinearColor(1.f, 1.f, 1.f, 0.04f));
		if (AnillosCompuesto.IsValidIndex(c))
		{
			AnillosCompuesto[c]->SetBrushColor(bElegido ? Col : Col * FLinearColor(0.55f, 0.55f, 0.55f, 0.5f));
			TxtCompuestoParada[c]->SetColorAndOpacity(FSlateColor(bElegido ? FLinearColor::White : FLinearColor(0.55f, 0.6f, 0.68f)));
		}
	}

	// ficha del compuesto elegido: solo al elegir (fase 0) y con pantalla completa
	{
		static const TCHAR* Descripciones[5] = {
			TEXT("Máximo agarre y calentamiento rápido. Ideal para clasificación o vueltas rápidas, pero se desgasta muy deprisa."),
			TEXT("Equilibrio entre ritmo y duración: sirve para tandas largas y estrategias versátiles."),
			TEXT("Menos agarre de salida y ritmo más lento, pero aguanta mucho más y se degrada poco en tandas largas."),
			TEXT("Dibujo moderado para pista húmeda, lluvia ligera o asfalto que se está secando. En seco se destroza."),
			TEXT("Canales profundos que evacuan mucha agua y evitan el aquaplaning con lluvia intensa. En seco no sirve.") };
		static const TCHAR* Cortas[5] = {
			TEXT("máximo agarre, dura poco"), TEXT("equilibrado"), TEXT("dura mucho, menos agarre"),
			TEXT("lluvia ligera o pista húmeda"), TEXT("lluvia intensa, sin aquaplaning") };
		const bool bVerFicha = Fase == 0 && !bHUDDividido;
		FichaNeumatico->SetVisibility(bVerFicha ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bVerFicha && !VistaNeumatico)
		{
			// la rueda 3D vive muy por debajo del circuito y solo se captura mientras se ve la ficha
			FActorSpawnParameters PS;
			PS.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			VistaNeumatico = GetWorld()->SpawnActor<AVistaNeumatico>(AVistaNeumatico::StaticClass(), FVector(0.f, 0.f, -150000.f), FRotator::ZeroRotator, PS);
			if (VistaNeumatico && VistaNeumatico->GetTextura())
			{
				ImgFichaRueda->SetBrushResourceObject(VistaNeumatico->GetTextura());
			}
		}
		if (VistaNeumatico)
		{
			VistaNeumatico->SetActiva(bVerFicha);
		}
		const ENeumaticoF1 Elegido = F1->GetNeumaticoBoxes();
		const int32 C = FMath::Clamp(static_cast<int32>(Elegido), 0, 4);
		const bool bMojado = F1->EsPistaMojada();
		const bool bDeLluvia = C >= 3;
		const FLinearColor ColorC = ACocheF1::ColorNeumatico(Elegido);
		if (bVerFicha)
		{
			if (VistaNeumatico)
			{
				VistaNeumatico->SetCompuesto(C);
			}
			PuntoFicha->SetBrushColor(ColorC);
			TxtFichaNombre->SetText(FText::FromString(FString::Printf(TEXT("%s%s"), *ACocheF1::NombreNeumatico(Elegido).ToString(), C == 4 ? TEXT("  (FULL WET)") : TEXT(""))));
			TxtFichaNombre->SetColorAndOpacity(FSlateColor(ColorC));
			TxtFichaTipo->SetText(FText::FromString(bDeLluvia ? TEXT("LLUVIA  ·  CON DIBUJO") : TEXT("SLICK  ·  PISO SECO")));
			const bool bApto = bDeLluvia == bMojado;
			TxtFichaApto->SetText(FText::FromString(bApto ? (bMojado ? TEXT("PARA ESTA LLUVIA") : TEXT("PARA PISTA SECA")) : (bMojado ? TEXT("NO APTO: LLUEVE") : TEXT("NO APTO: PISTA SECA"))));
			TxtFichaApto->SetColorAndOpacity(FSlateColor(bApto ? FLinearColor(0.25f, 0.9f, 0.5f) : FLinearColor(1.f, 0.35f, 0.25f)));
			TxtFichaDesc->SetText(FText::FromString(Descripciones[C]));
			// barras con los valores reales del coche: agarre ahora, agarre con el otro clima y duracion ahora
			float MaxDur = 0.f;
			for (int32 k = 0; k < 5; ++k)
			{
				MaxDur = FMath::Max(MaxDur, 1.f / ACocheF1::DesgasteBase(static_cast<ENeumaticoF1>(k), bMojado));
			}
			const float AgarreAhora = ACocheF1::AgarreBase(Elegido, bMojado);
			const float AgarreOtro = ACocheF1::AgarreBase(Elegido, !bMojado);
			const float Duracion = (1.f / ACocheF1::DesgasteBase(Elegido, bMojado)) / MaxDur;
			const float Valores[3] = { AgarreAhora / 1.1f, AgarreOtro / 1.1f, Duracion };
			const FString Etiquetas[3] = { bMojado ? TEXT("AGARRE MOJADO") : TEXT("AGARRE SECO"), bMojado ? TEXT("SI SE SECA") : TEXT("SI LLUEVE"), TEXT("DURACIÓN") };
			for (int32 b = 0; b < 3; ++b)
			{
				TxtFichaEtiqueta[b]->SetText(FText::FromString(Etiquetas[b]));
				TxtFichaValor[b]->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(Valores[b] * 100.f))));
				const float V = FMath::Clamp(Valores[b], 0.f, 1.f);
				const FLinearColor ColBarra = b == 1 ? FLinearColor(0.55f, 0.6f, 0.68f) : (V > 0.66f ? FLinearColor(0.25f, 0.9f, 0.5f) : (V > 0.4f ? FLinearColor(1.f, 0.72f, 0.15f) : FLinearColor(1.f, 0.3f, 0.2f)));
				for (int32 k = 0; k < 10; ++k)
				{
					SegmentosFicha[b * 10 + k]->SetBrushColor((k + 0.5f) / 10.f <= V ? ColBarra : FLinearColor(1.f, 1.f, 1.f, 0.1f));
				}
			}
			// vida estimada en vueltas (con un 25 % extra de desgaste medio por las curvas)
			float Vueltas = 0.f;
			if (const ACarreraGameMode* GMF = GetWorld()->GetAuthGameMode<ACarreraGameMode>())
			{
				const float Km = GMF->GetLongitudVuelta() / 100000.f;
				Vueltas = Km > 0.1f ? 1.f / (ACocheF1::DesgasteBase(Elegido, bMojado) * 1.25f * Km) : 0.f;
			}
			TxtFichaVida->SetText(Vueltas > 0.f
				? FText::FromString(FString::Printf(TEXT("VIDA ESTIMADA  ≈ %.1f VUELTAS%s"), Vueltas, bMojado ? TEXT(" EN MOJADO") : TEXT("")))
				: FText::GetEmpty());
		}
		if (Fase == 0 && bHUDDividido)
		{
			CortaCompuesto = FString::Printf(TEXT("%s: %s  ·  "), *ACocheF1::NombreNeumatico(Elegido).ToString(), Cortas[C]);
		}
		else
		{
			CortaCompuesto.Reset();
		}
	}

	// ruedas: se colocan por la posicion real de cada una (delante / detras, izquierda / derecha)
	FilaRuedas->SetVisibility(Fase >= 1 && !bHUDDividido ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FString RuedaActual;
	const UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(F1->GetVehicleMovementComponent());
	for (int32 r = 0; r < 4; ++r)
	{
		int32 Hueco = r;
		if (Mov && Mov->WheelSetups.IsValidIndex(r))
		{
			const FString Hueso = Mov->WheelSetups[r].BoneName.ToString();
			Hueco = (Hueso.Contains(TEXT("Front")) ? 0 : 2) + (Hueso.Contains(TEXT("Left")) ? 0 : 1);
		}
		if (!TilesRueda.IsValidIndex(Hueco))
		{
			continue;
		}
		const int32 Estado = F1->GetEstadoRueda(r);
		if (Estado == 1 && TxtTilesRueda.IsValidIndex(Hueco))
		{
			RuedaActual = TxtTilesRueda[Hueco]->GetText().ToString();
		}
		const bool bParpadeo = FMath::Fmod(Ahora, 0.6f) < 0.35f;
		FLinearColor Fondo = FLinearColor(1.f, 1.f, 1.f, 0.06f);
		FLinearColor Letra = Gris;
		if (Estado == 1) { Fondo = bParpadeo ? CianP * FLinearColor(1.f, 1.f, 1.f, 0.9f) : FLinearColor(0.f, 0.35f, 0.5f, 0.9f); Letra = Blanco; }
		if (Estado == 2) { Fondo = Verde * FLinearColor(0.8f, 0.8f, 0.8f, 0.9f); Letra = FLinearColor(0.01f, 0.03f, 0.02f); }
		if (Estado == 3) { Fondo = Ambar * FLinearColor(0.85f, 0.85f, 0.85f, 0.9f); Letra = FLinearColor(0.05f, 0.02f, 0.f); }
		TilesRueda[Hueco]->SetBrushColor(Fondo);
		TxtTilesRueda[Hueco]->SetColorAndOpacity(FSlateColor(Letra));
	}

	// barra de tiempo
	const bool bBarra = Fase == 1;
	BarraParada->SetVisibility(bBarra ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bBarra)
	{
		const int32 N = SegmentosParada.Num();
		const float Centro = F1->GetZonaParadaCentro();
		const int32 Marca = FMath::Clamp(FMath::FloorToInt(F1->GetMarcadorParada() * N), 0, N - 1);
		for (int32 k = 0; k < N; ++k)
		{
			const float X = (k + 0.5f) / N;
			const bool bZona = FMath::Abs(X - Centro) <= ACocheF1::AnchoZonaParada * 0.5f;
			FLinearColor C = bZona ? FLinearColor(0.05f, 0.55f, 0.2f, 0.95f) : FLinearColor(1.f, 1.f, 1.f, 0.08f);
			if (FMath::Abs(k - Marca) <= 0)
			{
				C = Blanco;
			}
			SegmentosParada[k]->SetBrushColor(C);
		}
	}

	FString Instruccion;
	if (Fase == 0)
	{
		Instruccion = CortaCompuesto.IsEmpty()
			? FString(TEXT("Compuesto: 1-5 / cruceta  ·  ESPACIO o A: empezar"))
			: CortaCompuesto + TEXT("ESPACIO o A para empezar");
	}
	else if (Fase == 1)
	{
		Instruccion = bHUDDividido && !RuedaActual.IsEmpty()
			? FString::Printf(TEXT("%s  ·  ESPACIO o A en la zona VERDE"), *RuedaActual)
			: FString(TEXT("Pulsa ESPACIO o A cuando el marcador blanco esté en la zona VERDE"));
	}
	TxtParadaInstruccion->SetText(FText::FromString(Instruccion));

	const bool bComentario = Ahora - F1->GetTiempoComentarioParada() < 1.1f || Fase == 2;
	const FString& Com = F1->GetComentarioParada();
	TxtParadaComentario->SetText(bComentario ? FText::FromString(Com) : FText::GetEmpty());
	TxtParadaComentario->SetColorAndOpacity(FSlateColor(Com.Contains(TEXT("ATASCADA")) || Com.Contains(TEXT("PULSA")) ? Ambar : Verde));
}

void UHUDCarreraWidget::ActualizarGuiaCurva(ACarreraGameMode* GM, ACarreraVehiculo* Vehiculo, float Dt)
{
	float Dist = 0.f, Angulo = 0.f, DistFreno = -1.f, VelCurva = 0.f, Exceso = 0.f;
	int32 Sentido = 1, Num = 0;
	const bool bCurva = GM && GM->GetProximaCurva(Vehiculo, Dist, Sentido, Angulo, &Num);
	const bool bGuia = GM && GM->GetGuiaFrenada(Vehiculo, DistFreno, VelCurva, Exceso);
	const ACocheF1* F1 = Cast<ACocheF1>(Vehiculo);
	const bool bBoxes = F1 && (F1->IsLimitadorBoxes() || F1->IsEnParada());
	const bool bFrenada = bGuia && DistFreno >= 0.f && DistFreno < 25000.f;
	const bool bVer = bCurva && bGuia && !bBoxes && !Vehiculo->bCarreraTerminada && Vehiculo->GetVelocidadKmh() > 60.f
		&& (Dist < 25000.f || bFrenada);
	OpacidadCurva = FMath::FInterpTo(OpacidadCurva, bVer ? 1.f : 0.f, Dt, bVer ? 10.f : 5.f);
	PanelCurva->SetVisibility(OpacidadCurva > 0.02f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	PanelCurva->SetRenderOpacity(OpacidadCurva);
	if (!bVer)
	{
		return;   // se apaga con el ultimo contenido
	}
	const FLinearColor Verde(0.2f, 0.85f, 0.45f);
	const FLinearColor Ambar(1.f, 0.68f, 0.12f);
	const FLinearColor Rojo(1.f, 0.2f, 0.14f);
	const bool bParpadeo = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.4f) < 0.24f;

	// flechas: una (rapida), dos (media) o tres (lenta); reflejadas si gira a la izquierda
	const int32 NumFlechas = Angulo >= 110.f ? 3 : (Angulo >= 65.f ? 2 : 1);
	for (int32 c = 0; c < ChevronesCurva.Num(); ++c)
	{
		ChevronesCurva[c]->SetVisibility(c < NumFlechas ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	IconoCurva->SetRenderScale(FVector2D(Sentido > 0 ? 1.f : -1.f, 1.f));

	// medidor: se llena en los ultimos 150 m antes del punto de frenada; en rojo si ya toca frenar
	const bool bFrenaYa = Exceso > 1.03f || (DistFreno >= 0.f && DistFreno < 800.f);
	const float Llenado = bFrenaYa ? 1.f : (DistFreno >= 0.f ? 1.f - FMath::Clamp(DistFreno / 15000.f, 0.f, 1.f) : 0.f);
	const int32 N = SegmentosFreno.Num();
	for (int32 k = 0; k < N; ++k)
	{
		const float X = (k + 0.5f) / N;
		FLinearColor C = X < 0.55f ? Verde : (X < 0.85f ? Ambar : Rojo);
		if (bFrenaYa)
		{
			C = Rojo;
		}
		SegmentosFreno[k]->SetBrushColor(X <= Llenado ? C : FLinearColor(1.f, 1.f, 1.f, 0.1f));
	}

	// textos
	TxtCurvaInfo->SetText(FText::FromString(FString::Printf(TEXT("CURVA %d  \u00B7  %d m"), Num, FMath::RoundToInt(Dist / 500.f) * 5)));
	TxtCurvaVel->SetText(bFrenada || bFrenaYa ? FText::FromString(FString::Printf(TEXT("%d KM/H"), FMath::RoundToInt(VelCurva / 5.f) * 5)) : FText::GetEmpty());
	FString Estado;
	FLinearColor ColorEstado = Blanco;
	if (bFrenaYa)
	{
		Estado = TEXT("FRENA");
		ColorEstado = (Exceso > 1.15f && !bParpadeo) ? FLinearColor(1.f, 0.85f, 0.8f) : Rojo;
	}
	else if (DistFreno >= 0.f)
	{
		Estado = FString::Printf(TEXT("%d m"), FMath::RoundToInt(DistFreno / 500.f) * 5);
		ColorEstado = Llenado > 0.55f ? Ambar : Blanco;
	}
	else
	{
		Estado = TEXT("A FONDO");
		ColorEstado = Verde;
	}
	TxtCurvaEstado->SetText(FText::FromString(Estado));
	TxtCurvaEstado->SetColorAndOpacity(FSlateColor(ColorEstado));
	// color de las flechas: segun lo cerrada que sea, rojo si toca frenar
	const FLinearColor ColorFlecha = bFrenaYa ? Rojo : (NumFlechas == 3 ? FLinearColor(1.f, 0.45f, 0.2f) : (NumFlechas == 2 ? Ambar : FLinearColor(0.92f, 0.94f, 0.97f)));
	for (UBorder* B : BarrasChevron)
	{
		B->SetBrushColor(ColorFlecha);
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
	// cierre del ultimo sector y, si es la mejor vuelta, se guarda su perfil para el delta
	if (SectorActual == 2 && VueltaSectores == Vuelta)
	{
		CerrarSector(2, Tiempo - InicioSector);
		SectorActual = 3;
	}
	if (PerfilActual.Num() == PuntosPerfil + 1 && Vehiculo->MejorVuelta > 0.f && Tiempo <= Vehiculo->MejorVuelta + 0.001f)
	{
		PerfilActual[PuntosPerfil] = Tiempo;
		float Ultimo = 0.f;
		for (float& V : PerfilActual)
		{
			V = V < 0.f ? Ultimo : V;
			Ultimo = V;
		}
		PerfilMejor = PerfilActual;
	}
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
	Medidor::FTramo TramoMedidor(Medidor::Hud);
	{
		// accesibilidad: el lienzo del HUD se dibuja a menor tamano y se amplia (los anclajes siguen en las esquinas)
		const float Escala = AjustesJuego::Get(AjustesJuego::EOpcion::EscalaHUD) / 100.f;
		const FVector2D Tam = MyGeometry.GetLocalSize();
		if (SlotLienzo && (!FMath::IsNearlyEqual(Escala, EscalaAplicada) || !Tam.Equals(TamAplicado, 0.5f)))
		{
			EscalaAplicada = Escala;
			TamAplicado = Tam;
			SlotLienzo->SetAnchors(FAnchors(0.f, 0.f));
			SlotLienzo->SetOffsets(FMargin(0.f, 0.f, Tam.X / Escala, Tam.Y / Escala));
			RaizHUD->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(Escala, Escala), FVector2D::ZeroVector, 0.f));
		}
	}
	if (TxtFPS && TxtFPS->GetVisibility() != ESlateVisibility::Collapsed)
	{
		++FramesFPS;
		TiempoFPS += InDeltaTime;
		if (TiempoFPS >= 0.5f)
		{
			TxtFPS->SetText(FText::FromString(FString::Printf(TEXT("%.0f FPS"), FramesFPS / TiempoFPS)));
			FramesFPS = 0;
			TiempoFPS = 0.f;
		}
	}
	Super::NativeTick(MyGeometry, InDeltaTime);
	ActualizarCelebracion(MyGeometry);
	TamPantalla = MyGeometry.GetLocalSize();
	ActualizarToasts();
	if (bLluviaHUD && !AudioLluvia && GetOwningPlayer() == GetWorld()->GetFirstPlayerController())
	{
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, TEXT("/Game/JuegoCarreras/Audio/F1_Lluvia.F1_Lluvia")))
		{
			AudioLluvia = UGameplayStatics::SpawnSound2D(this, S, 0.35f * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenEfectos), 1.f, 0.f, nullptr, true, false);
		}
	}
	if (bLluviaHUD && !bRadioLluvia && GetWorld()->GetTimeSeconds() > 3.f)
	{
		bRadioLluvia = true;
		RadioEquipo(TEXT("Radio_Lluvia"));
	}
	// Pruebas: -RepeticionPrueba abre la repeticion en cuanto salen los resultados
	static bool bRepPrueba = FParse::Param(FCommandLine::Get(), TEXT("RepeticionPrueba"));
	if (bRepPrueba && bResultadosVisibles && !bEnRepeticionHUD)
	{
		bRepPrueba = false;
		AlPulsarRepeticion();
		AlPulsarCocheSiguiente();   // el jugador no conduce en las pruebas: se sigue a un bot
	}
	if (bEnRepeticionHUD)
	{
		ACarreraGameMode* GMR = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
		ActualizarRepeticion(GMR ? GMR->GetReproductor() : nullptr);
		return;
	}
	if (bLluviaHUD)
	{
		const ACarreraVehiculo* VL = Cast<ACarreraVehiculo>(GetOwningPlayerPawn());
		ActualizarLluvia(InDeltaTime, VL ? VL->GetVelocidadKmh() : 0.f);
	}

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
		if (GM)
		{
			ActualizarSectores(GM, Vehiculo);
		}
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
			ActualizarGuiaCurva(GM, Vehiculo, InDeltaTime);
			// en el carril de boxes: distancia hasta el box
			if (const ACocheF1* F1Box = Cast<ACocheF1>(Vehiculo))
			{
				if (F1Box->IsLimitadorBoxes() && !F1Box->IsEnParada())
				{
					float Mejor = TNumericLimits<float>::Max();
					const FVector Delante = Vehiculo->GetActorForwardVector();
					if (AZonaPits* MiBox = const_cast<ACarreraGameMode*>(GM)->GetBoxDe(Vehiculo))
					{
						const FVector A = MiBox->GetActorLocation() - Vehiculo->GetActorLocation();
						if (FVector::DotProduct(A, Delante) > -300.f)
						{
							Mejor = FMath::Min(Mejor, A.Size2D());
						}
					}
					if (Mejor < 60000.f)
					{
						Aviso = FString::Printf(TEXT("TU BOX   %d m\nLIMITADOR 80 KM/H"), FMath::RoundToInt(Mejor / 100.f));
						TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.1f)));
					}
				}
			}
			// Avisos del equipo (por encima de la curva): reventon y "box, box"
			PanelAlerta->SetBrushColor(EstiloUI::Cristal);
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
					PanelAlerta->SetBrushColor(bParpadeo ? FLinearColor(0.6f, 0.03f, 0.03f, 0.85f) : FLinearColor(0.25f, 0.01f, 0.01f, 0.8f));
				}
				else if (PctDesgaste >= 70 && !bEnBoxes && !Vehiculo->bCarreraTerminada)
				{
					Aviso = FString::Printf(TEXT("BOX, BOX  ·  NEUMÁTICOS AL %d%%%s"), PctDesgaste, *Entrada);
					TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor::White));
					PanelAlerta->SetBrushColor(bParpadeo ? FLinearColor(0.62f, 0.22f, 0.02f, 0.85f) : FLinearColor(0.28f, 0.09f, 0.01f, 0.8f));
				}
				else if (PctDesgaste >= 50 && !bEnBoxes && Aviso.IsEmpty() && !Vehiculo->bCarreraTerminada)
				{
					Aviso = FString::Printf(TEXT("NEUMÁTICOS AL %d%%  ·  PREPARA LA PARADA"), PctDesgaste);
					TxtCurva->SetColorAndOpacity(FSlateColor(FLinearColor(1.f, 0.85f, 0.2f)));
				}
			}
			// con retrovisor: aviso en una sola linea y mas pequeño para no tapar la pista
			if (bAvisosCompactos)
			{
				Aviso.ReplaceInline(TEXT("\n"), TEXT("  ·  "));
			}
			if (bAvisosCompactos != bAlertaCompactaAplicada)
			{
				bAlertaCompactaAplicada = bAvisosCompactos;
				FSlateFontInfo F = TxtCurva->GetFont();
				F.Size = bAvisosCompactos ? 14 : 19;
				TxtCurva->SetFont(F);
				PanelAlerta->SetPadding(bAvisosCompactos ? FMargin(14.f, 3.f, 14.f, 4.f) : FMargin(20.f, 6.f, 20.f, 7.f));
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
			bAvisosCompactos = bVer;
			const float Escala = (bHUDDividido ? 0.8f : 1.f) * (bVer ? 0.82f : 1.f);
			PilaAvisos->SetRenderTransformPivot(FVector2D(0.5f, 0.f));
			PilaAvisos->SetRenderScale(FVector2D(Escala));
		}

		// Cambio manual: aviso al empezar y luz de cambio cerca del corte de inyeccion
		{
			const bool bJ2c = GetOwningLocalPlayer() && GetOwningLocalPlayer()->GetLocalPlayerIndex() == 1;
			if (Vehiculo->IsCambioManual())
			{
				const float RpmC = Vehiculo->GetFraccionRPM();
				const int32 MarchaC = Vehiculo->GetMarcha();
				const bool bSube = RpmC > 0.93f && MarchaC > 0 && MarchaC < 8;
				UChaosVehicleMovementComponent* MovC = Vehiculo->GetVehicleMovementComponent();
				const bool bBaja = !bSube && MarchaC > 2 && RpmC < 0.42f && MovC && MovC->GetBrakeInput() > 0.3f;
				const bool bParpadeo = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.2f) < 0.11f;
				TxtCambio->SetText(FText::FromString(bSube ? TEXT("¡CAMBIA ARRIBA!  SHIFT") : bBaja ? TEXT("REDUCE  ·  CTRL") : TEXT("MANUAL")));
				TxtCambio->SetColorAndOpacity(FSlateColor(bSube ? (bParpadeo ? FLinearColor(0.35f, 0.6f, 1.f) : FLinearColor::White)
					: bBaja ? FLinearColor(1.f, 0.6f, 0.1f) : Gris));
				TxtCambio->SetRenderScale(FVector2D(bSube ? 1.25f : bBaja ? 1.1f : 1.f));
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
				TxtCambio->SetRenderScale(FVector2D(1.f));
			}
			// luces de cambio: verdes, rojas y azules; todas azules parpadeando en el punto de cambio
			const float RpmL = Vehiculo->GetFraccionRPM();
			const int32 Encendidas = FMath::Clamp(FMath::RoundToInt((RpmL - 0.5f) / 0.43f * LucesCambio.Num()), 0, LucesCambio.Num());
			const bool bTope = RpmL > 0.93f;
			const bool bParpadeoL = FMath::Fmod(GetWorld()->GetRealTimeSeconds(), 0.16f) < 0.09f;
			for (int32 k = 0; k < LucesCambio.Num(); ++k)
			{
				FLinearColor C = k < 4 ? FLinearColor(0.1f, 0.95f, 0.3f) : k < 8 ? FLinearColor(1.f, 0.12f, 0.1f) : FLinearColor(0.25f, 0.5f, 1.f);
				if (bTope)
				{
					C = bParpadeoL ? FLinearColor(0.3f, 0.55f, 1.f) : FLinearColor(0.07f, 0.08f, 0.1f, 0.9f);
				}
				else if (k >= Encendidas)
				{
					C = FLinearColor(0.07f, 0.08f, 0.1f, 0.9f);
				}
				LucesCambio[k]->SetBrushColor(C);
			}
		}

		TxtVelocidad->SetText(FText::AsNumber(FMath::RoundToInt(Vehiculo->GetVelocidadKmh())));

		// Tablero de a bordo en las vistas interiores (cabina, T-cam, morro, ponton, onboard)
		{
			const bool bABordo = Vehiculo->GetModoCamara() >= 3;
			PanelABordo->SetVisibility(bABordo ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			Velocimetro->SetVisibility(bABordo ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			TxtCambio->SetVisibility(bABordo ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			if (LucesCambio.Num() && LucesCambio[0]->GetParent())
			{
				LucesCambio[0]->GetParent()->GetParent()->SetVisibility(bABordo ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			}
			if (bABordo)
			{
				// el volante gira con las ruedas delanteras (unos 90 grados a tope)
				if (UChaosVehicleMovementComponent* MovV = Vehiculo->GetVehicleMovementComponent())
				{
					AnguloVolante = FMath::FInterpTo(AnguloVolante, MovV->GetSteeringInput() * 90.f, InDeltaTime, 14.f);
					PanelABordo->SetRenderTransformAngle(AnguloVolante);
				}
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
			const bool bJ2 = GetOwningLocalPlayer() && GetOwningLocalPlayer()->GetLocalPlayerIndex() == 1;
			const float Ahora = GetWorld()->GetRealTimeSeconds();
			const bool bParpadeoT = FMath::Fmod(Ahora, 0.5f) < 0.3f;
			const FLinearColor CC = ACocheF1::ColorNeumatico(F1->GetNeumatico());
			const FString NombreC = ACocheF1::NombreNeumatico(F1->GetNeumatico()).ToString();
			AcentoF1->SetBrushColor(CC);
			InsigniaComp->SetBrushColor(CC);
			TxtInsignia->SetText(FText::FromString(NombreC.Left(1)));
			TxtInsignia->SetColorAndOpacity(FSlateColor(CC));
			TxtNeumatico->SetText(FText::FromString(NombreC));
			TxtNeumatico->SetColorAndOpacity(FSlateColor(FLinearColor::White));
			const float Vida = 1.f - F1->GetDesgaste();
			auto ColorVida = [](float V)
			{
				return V > 0.5f ? FMath::Lerp(FLinearColor(1.f, 0.8f, 0.1f), FLinearColor(0.15f, 0.95f, 0.35f), (V - 0.5f) * 2.f)
					: FMath::Lerp(FLinearColor(1.f, 0.12f, 0.1f), FLinearColor(1.f, 0.8f, 0.1f), V * 2.f);
			};
			const FLinearColor CV = ColorVida(Vida);
			TxtVida->SetText(FText::FromString(FString::Printf(TEXT("AGARRE %d%%"), FMath::RoundToInt(F1->GetFactorAgarre() * 100.f))));
			TxtVida->SetColorAndOpacity(FSlateColor(Gris));
			TxtVidaGrande->SetText(FText::FromString(FString::Printf(TEXT("%d%%"), 100 - Pct)));
			TxtVidaGrande->SetColorAndOpacity(FSlateColor(Pct >= 50 ? CV : FLinearColor::White));
			const int32 Llenos = FMath::CeilToInt(Vida * SegDesgaste.Num() - 0.01f);
			for (int32 k = 0; k < SegDesgaste.Num(); ++k)
			{
				const bool bLleno = k < Llenos && (Vida > 0.25f || bParpadeoT);
				SegDesgaste[k]->SetBrushColor(bLleno ? CV : FLinearColor(1.f, 1.f, 1.f, 0.08f));
			}
			// ruedas del mini coche: color segun vida; la pinchada en rojo parpadeando
			int32 SlotPinchada = -1;
			if (const UChaosWheeledVehicleMovementComponent* MovP = Cast<UChaosWheeledVehicleMovementComponent>(F1->GetVehicleMovementComponent()))
			{
				const int32 R = F1->GetRuedaPinchada();
				if (MovP->WheelSetups.IsValidIndex(R))
				{
					const FString Hueso = MovP->WheelSetups[R].BoneName.ToString();
					SlotPinchada = (Hueso.Contains(TEXT("Front")) ? 0 : 2) + (Hueso.Contains(TEXT("Left")) ? 0 : 1);
				}
			}
			for (int32 r = 0; r < RuedasMini.Num(); ++r)
			{
				RuedasMini[r]->SetBrushColor(r == SlotPinchada ? (bParpadeoT ? FLinearColor(1.f, 0.05f, 0.05f) : FLinearColor(0.25f, 0.f, 0.f)) : CV);
			}
			// proxima parada
			TxtBoxes->SetText(FText::FromString(bJ2 ? TEXT("PRÓXIMA PARADA  (8/9/0)") : TEXT("PRÓXIMA PARADA")));
			const int32 ElegidoBoxes = static_cast<int32>(F1->GetNeumaticoBoxes());
			for (int32 c = 0; c < ChipsBoxes.Num(); ++c)
			{
				const FLinearColor CChip = ACocheF1::ColorNeumatico(static_cast<ENeumaticoF1>(c));
				const bool bSel = c == ElegidoBoxes;
				ChipsBoxes[c]->SetBrushColor(bSel ? CChip : CChip * FLinearColor(1.f, 1.f, 1.f, 0.28f));
				ChipsBoxes[c]->SetRenderScale(FVector2D(bSel ? 1.12f : 1.f));
				TxtChipsBoxes[c]->SetColorAndOpacity(FSlateColor(bSel ? FLinearColor::White : CChip * FLinearColor(1.f, 1.f, 1.f, 0.6f)));
			}
			// DRS: pastilla verde que late, rotulo grande, campo de vision mas abierto y lineas de velocidad
			const bool bDRS = F1->IsDRSAbierto();
			if (bDRS && !bDRSAntes)
			{
				InicioDRS = Ahora;
			}
			bDRSAntes = bDRS;
			const float Latido = 0.5f + 0.5f * FMath::Sin(Ahora * 9.f);
			FondoDRS->SetBrushColor(bDRS ? FMath::Lerp(FLinearColor(0.02f, 0.55f, 0.2f), FLinearColor(0.1f, 0.95f, 0.4f), Latido) : FLinearColor(1.f, 1.f, 1.f, 0.07f));
			TxtDRS->SetText(FText::FromString(bDRS ? TEXT("DRS  ABIERTO") : TEXT("DRS")));
			TxtDRS->SetColorAndOpacity(FSlateColor(bDRS ? FLinearColor(0.01f, 0.06f, 0.02f) : Gris));
			const bool bPuedeDRS = F1->GetVelocidadKmh() >= F1->VelocidadMinimaDRS && !F1->IsLimitadorBoxes() && !F1->EsPistaMojada();
			TxtDRSEstado->SetText(FText::FromString(bDRS ? TEXT("+ PUNTA")
				: F1->EsPistaMojada() ? TEXT("PISTA MOJADA")
				: bPuedeDRS ? (bJ2 ? TEXT("ENTER / RB") : TEXT("PULSA  E"))
				: FString::Printf(TEXT("MÍN %d KM/H"), FMath::RoundToInt(F1->VelocidadMinimaDRS))));
			TxtDRSEstado->SetColorAndOpacity(FSlateColor(bDRS ? FLinearColor(0.01f, 0.06f, 0.02f) : bPuedeDRS ? FLinearColor(0.3f, 0.95f, 0.5f) : Gris));
			const float TDrs = Ahora - InicioDRS;
			const bool bVerRotulo = bDRS && TDrs < 1.3f;
			TxtDRSGrande->SetVisibility(bVerRotulo ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			if (bVerRotulo)
			{
				const float E = FMath::Clamp(TDrs / 0.25f, 0.f, 1.f);
				TxtDRSGrande->SetRenderScale(FVector2D(FMath::Lerp(1.8f, 1.f, 1.f - FMath::Pow(1.f - E, 3.f))));
				TxtDRSGrande->SetRenderOpacity(FMath::Min(E, FMath::Clamp((1.3f - TDrs) / 0.4f, 0.f, 1.f)));
				TxtDRSGrande->SetText(FText::FromString(TEXT("DRS ABIERTO")));
			}
			IntensidadDRS = FMath::FInterpTo(IntensidadDRS, bDRS ? FMath::Clamp(F1->GetVelocidadKmh() / 280.f, 0.3f, 1.f) : 0.f, GetWorld()->GetDeltaSeconds(), 5.f);
			const FVector2D Centro = TamPantalla * 0.5f;
			const float Radio = TamPantalla.Size() * 0.5f;
			for (int32 k = 0; k < LineasVelocidad.Num(); ++k)
			{
				UBorder* L = LineasVelocidad[k];
				if (IntensidadDRS < 0.02f)
				{
					L->SetVisibility(ESlateVisibility::Collapsed);
					continue;
				}
				L->SetVisibility(ESlateVisibility::HitTestInvisible);
				FVector2D& D = DatosLineas[k];
				D.Y = FMath::Fmod(D.Y + GetWorld()->GetDeltaSeconds() * (1.4f + 0.3f * (k % 3)), 1.f);
				const FVector2D Dir(FMath::Cos(D.X), FMath::Sin(D.X));
				const float R = Radio * (0.55f + 0.45f * D.Y);
				SlotsLineas[k]->SetPosition(Centro + Dir * R);
				SlotsLineas[k]->SetSize(FVector2D(3.f, 60.f + 140.f * IntensidadDRS));
				L->SetRenderTransformAngle(FMath::RadiansToDegrees(D.X) + 90.f);
				L->SetBrushColor(FLinearColor(0.85f, 1.f, 0.9f, 0.28f * IntensidadDRS * FMath::Sin(D.Y * PI)));
			}

			ActualizarPanelParada(F1);
			if (F1->IsEnParada())
			{
				if (!F1->IsParadaInteractiva())
				{
					MostrarMensaje(FText::FromString(FString::Printf(TEXT("PIT STOP\nCambiando a %s...  %.1f s"),
						*ACocheF1::NombreNeumatico(F1->GetNeumaticoBoxes()).ToString(), F1->GetSegundosParada())), 0.2f);
				}
				// ESPACIO / Enter / boton A: confirmar compuesto o apretar la tuerca
				if (APlayerController* PCParada = GetOwningPlayer())
				{
					if (PCParada->WasInputKeyJustPressed(EKeys::SpaceBar) || PCParada->WasInputKeyJustPressed(EKeys::Enter)
						|| PCParada->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom) || PCParada->WasInputKeyJustPressed(EKeys::LeftMouseButton))
					{
						F1->PulsarAccionParada();
					}
				}
				bEstabaEnParada = true;
			}
			else if (bEstabaEnParada)
			{
				// los avisos de desgaste se rearman al salir con gomas nuevas (no durante la parada:
				// con las gomas viejas al 90 % saltaba un "BOX, BOX" en cada fotograma)
				bEstabaEnParada = false;
				bAvisoDesgaste = false;
				bParadaHecha = true;
				Notificar(FString::Printf(TEXT("NEUMÁTICOS %s PUESTOS"), *ACocheF1::NombreNeumatico(F1->GetNeumatico()).ToString()),
					FString::Printf(TEXT("Parada de %.1f s  ·  agarre al 100%%"), F1->GetUltimoTiempoParada()), ACocheF1::ColorNeumatico(F1->GetNeumatico()), TEXT("OK"), 4.f);
				bAvisoMitad = false;
			}
			else if (F1->IsEnZonaBoxes() && !bParadaHecha && !Vehiculo->bCarreraTerminada && Vehiculo->VueltaActual > 0)
			{
				MostrarMensaje(FText::FromString(TEXT("BOX: frena y detente para cambiar neumáticos")), 0.2f);
			}
			if (!F1->IsEnZonaBoxes())
			{
				bParadaHecha = false;
			}
			if (F1->IsPinchado() && !bAvisoPinchazo)
			{
				bAvisoPinchazo = true;
				Notificar(TEXT("¡REVENTÓN!"), TEXT("Vuelve a boxes con cuidado"), FLinearColor(1.f, 0.1f, 0.1f), TEXT("!"), 5.f);
				RadioEquipo(TEXT("Radio_Box"));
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
					Notificar(TEXT("LIMITADOR DE BOXES"), TEXT("Velocidad máxima 80 km/h"), FLinearColor(1.f, 0.85f, 0.1f), TEXT("80"), 3.f);
				}
			}
			if (Pct >= 70 && !bAvisoDesgaste && !bEstabaEnParada)
			{
				bAvisoDesgaste = true;
				Notificar(TEXT("BOX, BOX"), FString::Printf(TEXT("Neumáticos al %d%%: el coche desliza y frena peor"), Pct), FLinearColor(1.f, 0.35f, 0.05f), TEXT("!"), 5.f);
				RadioEquipo(TEXT("Radio_Box"));
			}
			if (Pct >= 50 && !bAvisoMitad && !bEstabaEnParada)
			{
				bAvisoMitad = true;
				Notificar(TEXT("NEUMÁTICOS A MEDIA VIDA"), TEXT("Empiezas a perder agarre en curva"), FLinearColor(1.f, 0.8f, 0.1f), TEXT("50"), 4.f);
			}
		}

		if (GM)
		{
			ActualizarBanderas(GM, Vehiculo);
		}
		if (TotalVueltas > 1 && Vehiculo->VueltaActual == TotalVueltas && !Vehiculo->bCarreraTerminada && !bRadioUltima)
		{
			bRadioUltima = true;
			RadioEquipo(TEXT("Radio_UltimaVuelta"));
		}
		if (Vehiculo->bCarreraTerminada && !bRadioFinal && GM)
		{
			bRadioFinal = true;
			if (GM->GetPosicion(Vehiculo) == 1 && GM->NumeroVueltas > 1)
			{
				RadioEquipo(TEXT("Radio_Victoria"));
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
	ActualizarPausa(const_cast<ACarreraPlayerController*>(PC), bPausa);
}

void UHUDCarreraWidget::ActualizarPausa(ACarreraPlayerController* PC, bool bPausa)
{
	const float Dt = FMath::Min(GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f, 0.05f);
	const bool bAjustes = AjustesPausa && AjustesPausa->GetVisibility() != ESlateVisibility::Collapsed;
	if (!bPausa)
	{
		if (bAjustes) { CerrarAjustesPausa(); }
		bPausaAntes = false;
		return;
	}
	if (!bPausaAntes)
	{
		bPausaAntes = true;
		SelPausa = 0;
		AparicionPausa = 0.f;
		const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
		FString Info = GI ? GI->GetPistaActual().Nombre.ToString().ToUpper() : FString();
		if (TxtCabeceraTorre) { Info += TEXT("   ·   ") + TxtCabeceraTorre->GetText().ToString(); }
		TxtPausaInfo->SetText(FText::FromString(Info));
		int32 CatPrueba = -1;   // pruebas: -PausaAjustes=2 abre los ajustes (controles) al pausar
		if (FParse::Value(FCommandLine::Get(), TEXT("PausaAjustes="), CatPrueba) && CatPrueba >= 0)
		{
			AbrirAjustesPausa(CatPrueba);
		}
	}
	AparicionPausa = FMath::Min(1.f, AparicionPausa + FApp::GetDeltaTime() / 0.3f);
	const float E = 1.f - FMath::Pow(1.f - AparicionPausa, 3.f);
	ColumnaPausa->SetRenderTranslation(FVector2D((1.f - E) * -140.f, 0.f));
	ColumnaPausa->SetRenderOpacity(E);
	if (!bAjustes && PC)
	{
		auto Pulsada = [PC](std::initializer_list<FKey> Ks) { for (const FKey& K : Ks) { if (PC->WasInputKeyJustPressed(K)) { return true; } } return false; };
		if (Pulsada({ EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up, EKeys::Gamepad_LeftStick_Up })) { SelPausa = (SelPausa + 4) % 5; }
		if (Pulsada({ EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Down })) { SelPausa = (SelPausa + 1) % 5; }
		for (int32 k = 0; k < ElementosPausa.Num(); ++k)
		{
			if (ElementosPausa[k].Boton->IsHovered()) { SelPausa = k; }
		}
		if (Pulsada({ EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }))
		{
			switch (SelPausa)
			{
			case 0: AlPulsarContinuar(); return;
			case 1: AlPulsarAjustes(); break;
			case 2: AlPulsarControles(); break;
			case 3: AlPulsarReiniciar(); return;
			default: AlPulsarMenu(); return;
			}
		}
	}
	for (int32 k = 0; k < ElementosPausa.Num(); ++k)
	{
		EstiloUI::PintarElementoMenu(ElementosPausa[k], k == SelPausa, FApp::GetDeltaTime());
	}
}

void UHUDCarreraWidget::AbrirAjustesPausa(int32 Categoria)
{
	if (!AjustesPausa)
	{
		AjustesPausa = CreateWidget<UAjustesWidget>(GetOwningPlayer(), UAjustesWidget::StaticClass());
		UCanvasPanelSlot* S = RaizAjustes->AddChildToCanvas(AjustesPausa);
		S->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
		S->SetOffsets(FMargin(0.f));
		AjustesPausa->AlCerrar.AddUObject(this, &UHUDCarreraWidget::CerrarAjustesPausa);
	}
	AjustesPausa->SetVisibility(ESlateVisibility::Visible);
	ColumnaPausa->SetVisibility(ESlateVisibility::Collapsed);
	AjustesPausa->Abrir(Categoria);
}

void UHUDCarreraWidget::CerrarAjustesPausa()
{
	if (AjustesPausa)
	{
		AjustesPausa->SetVisibility(ESlateVisibility::Collapsed);
	}
	ColumnaPausa->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (APlayerController* PC = GetOwningPlayer())
	{
		FInputModeGameAndUI Modo;
		Modo.SetHideCursorDuringCapture(false);
		PC->SetInputMode(Modo);   // el foco vuelve al juego: ESC vuelve a ser "continuar"
	}
}

void UHUDCarreraWidget::AlPulsarAjustes() { AbrirAjustesPausa(0); }
void UHUDCarreraWidget::AlPulsarControles() { AbrirAjustesPausa(2); }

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
	TxtBotonSiguiente->SetText(FText::FromString(TEXT("CORRER OTRA VEZ")));

	// animacion segun el resultado; el panel de resultados aparece al terminarla
	int32 PosFinal = 1;
	int32 NumCoches = 1;
	if (const ACarreraGameMode* GMP = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this)))
	{
		NumCoches = GMP->GetNumeroCoches();
		PosFinal = NumCoches > 1 ? GMP->GetPosicion(Vehiculo) : 1;
	}
	if (FParse::Value(FCommandLine::Get(), TEXT("FinalPos="), PosFinal))   // pruebas
	{
		NumCoches = FMath::Max(NumCoches, 10);
	}
	UCarreraGameInstance* GICamp = GetGameInstance<UCarreraGameInstance>();
	const bool bCamp = GICamp && GICamp->bCampeonatoActivo;
	if (bCamp)
	{
		PrepararFinalCampeonato(GICamp, PosFinal, NumCoches);
	}
	TipoFinal = NumCoches <= 1 ? 3 : PosFinal == 1 ? 0 : PosFinal <= 3 ? 1 : 2;
	const bool bClasif = bCamp && GICamp->bSesionClasificacion;
	static const FLinearColor Oro(1.f, 0.74f, 0.12f), Plata(0.78f, 0.82f, 0.9f), Bronce(0.86f, 0.5f, 0.24f);
	const FLinearColor ColorPodio = PosFinal == 1 ? Oro : PosFinal == 2 ? Plata : Bronce;
	TxtFinalPos->SetText(FText::FromString(FString::Printf(TEXT("P%d"), PosFinal)));
	if (TipoFinal == 0)
	{
		TxtFinalTitulo->SetText(FText::FromString(TEXT("¡VICTORIA!")));
		TxtFinalSub->SetText(FText::FromString(FString::Printf(TEXT("Has ganado el Gran Premio por delante de %d rivales"), NumCoches - 1)));
		FranjaFinal->SetBrushColor(FLinearColor(0.08f, 0.05f, 0.0f, 0.92f));
		TxtFinalPos->SetColorAndOpacity(Oro);
		TxtFinalTitulo->SetColorAndOpacity(Oro);
	}
	else if (TipoFinal == 1)
	{
		TxtFinalTitulo->SetText(FText::FromString(TEXT("¡PODIO!")));
		TxtFinalSub->SetText(FText::FromString(FString::Printf(TEXT("Terminas %d.º de %d  ·  ¡a por la victoria!"), PosFinal, NumCoches)));
		FranjaFinal->SetBrushColor(FLinearColor(0.03f, 0.04f, 0.06f, 0.92f));
		TxtFinalPos->SetColorAndOpacity(ColorPodio);
		TxtFinalTitulo->SetColorAndOpacity(ColorPodio);
	}
	else if (TipoFinal == 2)
	{
		TxtFinalTitulo->SetText(FText::FromString(TEXT("CARRERA TERMINADA")));
		TxtFinalSub->SetText(FText::FromString(FString::Printf(TEXT("Terminas %d.º de %d  ·  la próxima es tuya"), PosFinal, NumCoches)));
		FranjaFinal->SetBrushColor(FLinearColor(0.16f, 0.01f, 0.02f, 0.92f));
		TxtFinalPos->SetColorAndOpacity(FLinearColor(0.95f, 0.25f, 0.25f));
		TxtFinalTitulo->SetColorAndOpacity(FLinearColor(0.92f, 0.9f, 0.9f));
	}
	else
	{
		TxtFinalTitulo->SetText(FText::FromString(TEXT("¡BANDERA A CUADROS!")));
		TxtFinalSub->SetText(FText::FromString(FString::Printf(TEXT("Tiempo total  %s"), *FormatearTiempo(Total).ToString())));
		FranjaFinal->SetBrushColor(FLinearColor(0.02f, 0.06f, 0.08f, 0.92f));
		TxtFinalPos->SetText(FText::FromString(TEXT("P1")));
		TxtFinalPos->SetColorAndOpacity(Oro);
		TxtFinalTitulo->SetColorAndOpacity(FLinearColor(0.2f, 0.9f, 1.f));
	}
	if (bClasif)
	{
		// clasificacion: nada de "derrota"; el puesto es el de salida
		TxtFinalTitulo->SetText(FText::FromString(PosFinal == 1 ? TEXT("\u00A1POLE POSITION!") : TEXT("CLASIFICACI\u00D3N")));
		const FPilotoCampeonato* Yo = GICamp->Pilotos.FindByPredicate([](const FPilotoCampeonato& P) { return P.bJugador; });
		TxtFinalSub->SetText(FText::FromString(FString::Printf(TEXT("Saldr\u00E1s %d.\u00BA de %d  \u00B7  vuelta %s"), PosFinal, NumCoches,
			*FormatearTiempo(Yo ? Yo->TiempoClasificacion : 0.f).ToString())));
		if (TipoFinal == 2)
		{
			TipoFinal = 3;
			FranjaFinal->SetBrushColor(FLinearColor(0.02f, 0.06f, 0.08f, 0.92f));
			TxtFinalPos->SetText(FText::FromString(FString::Printf(TEXT("P%d"), PosFinal)));
			TxtFinalPos->SetColorAndOpacity(FLinearColor(0.2f, 0.9f, 1.f));
			TxtFinalTitulo->SetColorAndOpacity(FLinearColor(0.2f, 0.9f, 1.f));
		}
	}
	else if (bCamp && GICamp->Ronda >= GICamp->NumRondas)
	{
		// ultima ronda: el titulo del campeonato manda
		const TArray<int32> Gen = GICamp->ClasificacionGeneral();
		const bool bCampeon = Gen.Num() > 0 && GICamp->Pilotos[Gen[0]].bJugador;
		if (bCampeon)
		{
			TipoFinal = 0;
			TxtFinalPos->SetText(FText::FromString(TEXT("P1")));
			TxtFinalTitulo->SetText(FText::FromString(TEXT("\u00A1CAMPE\u00D3N DEL MUNDO!")));
			TxtFinalPos->SetColorAndOpacity(Oro);
			TxtFinalTitulo->SetColorAndOpacity(Oro);
			FranjaFinal->SetBrushColor(FLinearColor(0.08f, 0.05f, 0.0f, 0.92f));
		}
		const int32 MiPuesto = Gen.IndexOfByPredicate([&](int32 I) { return GICamp->Pilotos[I].bJugador; }) + 1;
		TxtFinalSub->SetText(FText::FromString(bCampeon
			? FString::Printf(TEXT("Campe\u00F3n con %d puntos tras %d rondas"), GICamp->Pilotos[Gen[0]].Puntos, GICamp->NumRondas)
			: FString::Printf(TEXT("Campeonato terminado  \u00B7  %d.\u00BA en la general  \u00B7  campe\u00F3n: %s"), MiPuesto, Gen.Num() ? *GICamp->Pilotos[Gen[0]].Nombre : TEXT("-"))));
	}

	// confeti: dorado/blanco al ganar, colores del podio, ninguno si quedas fuera
	Papeles.SetNum(Confeti.Num());
	const FVector2D Tam = GetCachedGeometry().GetLocalSize().X > 10.f ? GetCachedGeometry().GetLocalSize() : FVector2D(1920.f, 1080.f);
	for (int32 k = 0; k < Confeti.Num(); ++k)
	{
		FPapel& P = Papeles[k];
		P.Pos = FVector2D(FMath::FRandRange(0.f, Tam.X), FMath::FRandRange(-Tam.Y * 1.2f, -20.f));
		P.Vel = FVector2D(FMath::FRandRange(-40.f, 40.f), FMath::FRandRange(160.f, 320.f));
		P.Rot = FMath::FRandRange(0.f, 360.f);
		P.VRot = FMath::FRandRange(-360.f, 360.f);
		P.Fase = FMath::FRandRange(0.f, 6.28f);
		static const FLinearColor Colores[] = { FLinearColor(1.f, 0.74f, 0.12f), FLinearColor::White, FLinearColor(0.1f, 0.85f, 1.f),
			FLinearColor(1.f, 0.2f, 0.35f), FLinearColor(0.3f, 1.f, 0.45f) };
		const FLinearColor C = TipoFinal == 0 || TipoFinal == 3 ? Colores[k % 5] : (k % 2 ? ColorPodio : FLinearColor::White);
		Confeti[k]->SetBrushColor(C);
		Confeti[k]->SetVisibility(TipoFinal == 2 ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	InicioFinal = GetWorld()->GetRealTimeSeconds();
	bResultadosVisibles = false;
	CapaFinal->SetVisibility(ESlateVisibility::HitTestInvisible);

	if (ACarreraPlayerController* PC = Cast<ACarreraPlayerController>(GetOwningPlayer()))
	{
		PC->MostrarCursor(true);
	}
}

void UHUDCarreraWidget::Notificar(const FString& Titulo, const FString& Detalle, const FLinearColor& Color, const FString& Icono, float Duracion)
{
	if (Toasts.Num() == 0)
	{
		return;
	}
	// hueco libre o, si no hay, el mas antiguo. Si ya se ve uno con el mismo titulo, se reutiliza
	// (nunca dos avisos iguales apilados)
	const float Ahora = GetWorld()->GetRealTimeSeconds();
	int32 Elegido = 0;
	int32 Igual = INDEX_NONE;
	for (int32 k = 0; k < Toasts.Num(); ++k)
	{
		if (Ahora - Toasts[k].Inicio <= Toasts[k].Duracion && Toasts[k].Titulo->GetText().ToString() == Titulo)
		{
			Igual = k;
		}
	}
	for (int32 k = 0; k < Toasts.Num() && Igual == INDEX_NONE; ++k)
	{
		if (Ahora - Toasts[k].Inicio > Toasts[k].Duracion)
		{
			Elegido = k;
			break;
		}
		if (Toasts[k].Inicio < Toasts[Elegido].Inicio)
		{
			Elegido = k;
		}
	}
	FToast& T = Toasts[Igual != INDEX_NONE ? Igual : Elegido];
	// el que ya estaba se queda quieto (sin volver a entrar deslizando)
	T.Inicio = Igual != INDEX_NONE ? Ahora - 0.3f : Ahora;
	T.Duracion = Duracion;
	T.Titulo->SetText(FText::FromString(Titulo));
	T.Titulo->SetColorAndOpacity(FSlateColor(Color));
	T.Detalle->SetText(FText::FromString(Detalle));
	T.Icono->SetBrushColor(Color);
	T.TxtIcono->SetText(FText::FromString(Icono));
	T.Caja->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHUDCarreraWidget::ActualizarToasts()
{
	if (!GetWorld())
	{
		return;
	}
	const float Ahora = GetWorld()->GetRealTimeSeconds();
	for (FToast& T : Toasts)
	{
		const float Edad = Ahora - T.Inicio;
		if (Edad > T.Duracion + 0.35f)
		{
			T.Caja->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		const float Entra = 1.f - FMath::Pow(1.f - FMath::Clamp(Edad / 0.28f, 0.f, 1.f), 3.f);
		const float Sale = FMath::Clamp((T.Duracion + 0.35f - Edad) / 0.35f, 0.f, 1.f);
		T.Caja->SetRenderTranslation(FVector2D((1.f - Entra) * 380.f, 0.f));
		T.Caja->SetRenderOpacity(FMath::Min(Entra, Sale));
		// el icono late los primeros segundos
		T.Icono->SetRenderScale(FVector2D(1.f + 0.12f * FMath::Max(0.f, FMath::Sin(Edad * 10.f)) * FMath::Clamp(1.5f - Edad, 0.f, 1.f)));
	}
}

void UHUDCarreraWidget::ActualizarCelebracion(const FGeometry& Geo)
{
	if (InicioFinal < 0.f || !CapaFinal)
	{
		return;
	}
	const float T = GetWorld()->GetRealTimeSeconds() - InicioFinal;
	const FVector2D Tam = Geo.GetLocalSize();
	const float Dt = FMath::Min(GetWorld()->GetDeltaSeconds() / FMath::Max(GetWorld()->GetWorldSettings()->GetEffectiveTimeDilation(), 0.01f), 0.05f);
	auto Tramo = [T](float A, float B) { return FMath::Clamp((T - A) / (B - A), 0.f, 1.f); };
	auto SalidaSuave = [](float X) { return 1.f - FMath::Pow(1.f - X, 3.f); };
	auto Rebote = [](float X) { const float C = 1.9f; return 1.f + (C + 1.f) * FMath::Pow(X - 1.f, 3.f) + C * FMath::Pow(X - 1.f, 2.f); };
	const bool bPierde = TipoFinal == 2;

	// velo oscuro (rojizo si pierdes) y destello blanco al aparecer la posicion
	const float Velo = SalidaSuave(Tramo(0.f, 0.4f)) * (bPierde ? 0.62f : 0.45f);
	VeloFinal->SetBrushColor(bPierde ? FLinearColor(0.035f, 0.f, 0.005f, Velo) : FLinearColor(0.f, 0.f, 0.f, Velo));
	const float Destello = bPierde ? 0.f : FMath::Max(0.f, 1.f - FMath::Abs(T - 0.55f) / 0.18f) * 0.55f;
	DestelloFinal->SetBrushColor(FLinearColor(1.f, 0.97f, 0.85f, Destello));

	// la franja barre la pantalla; a los 3 s sube y se encoge para dejar sitio a los resultados
	const float Barrido = Rebote(Tramo(0.12f, 0.55f));
	const float Subida = SalidaSuave(Tramo(3.f, 3.6f));
	const float Temblor = bPierde ? FMath::Sin(T * 60.f) * 10.f * (1.f - Tramo(0.55f, 0.95f)) * Tramo(0.5f, 0.55f) : 0.f;
	FWidgetTransform TF;
	TF.Scale = FVector2D(FMath::Max(Barrido, 0.001f), 1.f) * FMath::Lerp(1.f, 0.62f, Subida);
	TF.Angle = -3.f * (1.f - Subida);
	TF.Translation = FVector2D(Temblor, -Subida * (Tam.Y * 0.5f - 95.f));
	FranjaFinal->SetRenderTransform(TF);

	// posicion gigante con golpe de escala; titulo entra deslizando; latido al ganar
	const float Golpe = Tramo(0.45f, 0.8f);
	TxtFinalPos->SetRenderOpacity(Golpe);
	TxtFinalPos->SetRenderScale(FVector2D(FMath::Lerp(3.2f, 1.f, SalidaSuave(Golpe))) * (TipoFinal == 0 ? 1.f + 0.05f * FMath::Sin(T * 5.f) * Tramo(0.8f, 1.2f) : 1.f));
	const float Entrada = SalidaSuave(Tramo(0.65f, 1.05f));
	TxtFinalTitulo->SetRenderOpacity(Entrada);
	TxtFinalTitulo->SetRenderTranslation(FVector2D((1.f - Entrada) * 500.f, 0.f));
	TxtFinalSub->SetRenderOpacity(Tramo(1.05f, 1.5f));

	// tiras a cuadros: aparecen con el barrido y se desplazan en sentidos opuestos
	for (int32 i = 0; i < TirasMeta.Num(); ++i)
	{
		const float Desp = FMath::Fmod(T * 90.f, 44.f) * (i == 0 ? -1.f : 1.f);
		TirasMeta[i]->SetRenderTranslation(FVector2D(Desp, -Subida * (Tam.Y * 0.5f - 95.f) * 0.62f - (i == 0 ? -1.f : 1.f) * Subida * 50.f));
		TirasMeta[i]->SetRenderOpacity(Tramo(0.3f, 0.6f) * (bPierde ? 0.35f : 0.9f) * (1.f - 0.6f * Subida));
	}

	// confeti cayendo con balanceo y giro (se recicla arriba al salir de pantalla durante 6 s)
	if (!bPierde)
	{
		for (int32 k = 0; k < Confeti.Num() && k < Papeles.Num(); ++k)
		{
			FPapel& P = Papeles[k];
			P.Pos += FVector2D(P.Vel.X + FMath::Sin(T * 3.f + P.Fase) * 60.f, P.Vel.Y) * Dt;
			P.Rot += P.VRot * Dt;
			if (P.Pos.Y > Tam.Y + 30.f && T < 6.f)
			{
				P.Pos = FVector2D(FMath::FRandRange(0.f, Tam.X), -30.f);
			}
			SlotsConfeti[k]->SetPosition(P.Pos);
			Confeti[k]->SetRenderTransformAngle(P.Rot);
			Confeti[k]->SetRenderScale(FVector2D(FMath::Abs(FMath::Cos(T * 4.f + P.Fase)) * 0.8f + 0.2f, 1.f));
		}
	}

	if (!bResultadosVisibles && T > 3.2f)
	{
		bResultadosVisibles = true;
		PanelFinal->SetVisibility(ESlateVisibility::Visible);
	}
	if (bResultadosVisibles)
	{
		const float A = SalidaSuave(Tramo(3.2f, 3.7f));
		PanelFinal->SetRenderOpacity(A);
		PanelFinal->SetRenderTranslation(FVector2D(0.f, (1.f - A) * 60.f + 60.f));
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

void UHUDCarreraWidget::AlPulsarSiguiente()
{
	UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
	if (GI && GI->bCampeonatoActivo)
	{
		GI->ContinuarCampeonato();
		return;
	}
	AlPulsarReiniciar();
}

void UHUDCarreraWidget::PrepararFinalCampeonato(UCarreraGameInstance* GI, int32& InOutPos, int32& InOutCoches)
{
	auto Equipo = [GI](int32 Coche)
	{
		FString N = GI->Coches.IsValidIndex(Coche) ? GI->Coches[Coche].Nombre.ToString().Replace(TEXT("F1 "), TEXT("")) : FString();
		int32 Esp = INDEX_NONE;
		if (N.FindLastChar(TEXT(' '), Esp)) { N = N.Left(Esp); }
		return N.ToUpper().Left(13);
	};
	InOutCoches = GI->Pilotos.Num();
	FString T;
	if (GI->bSesionClasificacion)
	{
		TxtTituloResultados->SetText(FText::FromString(TEXT("PARRILLA")));
		TxtBotonSiguiente->SetText(FText::FromString(TEXT("IR A LA CARRERA  \u203A")));
		T = FString::Printf(TEXT("RONDA %d/%d  \u00B7  CLASIFICACI\u00D3N\n\n"), GI->Ronda, GI->NumRondas);
		const float Pole = GI->Parrilla.Num() ? GI->Pilotos[GI->Parrilla[0]].TiempoClasificacion : 0.f;
		for (int32 k = 0; k < GI->Parrilla.Num(); ++k)
		{
			const FPilotoCampeonato& P = GI->Pilotos[GI->Parrilla[k]];
			const FString Dif = k == 0 ? FormatearTiempo(P.TiempoClasificacion).ToString() : FString::Printf(TEXT("+%.3f"), P.TiempoClasificacion - Pole);
			T += FString::Printf(TEXT("%s%2d  %-4s %-13s %9s\n"), P.bJugador ? TEXT("\u25BA") : TEXT(" "), k + 1, *P.Nombre, *Equipo(P.Coche), *Dif);
			if (P.bJugador) { InOutPos = k + 1; }
		}
	}
	else
	{
		const bool bUltima = GI->Ronda >= GI->NumRondas;
		TxtTituloResultados->SetText(FText::FromString(bUltima ? TEXT("CAMPEONATO FINAL") : TEXT("CAMPEONATO")));
		TxtBotonSiguiente->SetText(FText::FromString(bUltima ? TEXT("TERMINAR  \u203A") : TEXT("SIGUIENTE RONDA  \u203A")));
		const FPilotoCampeonato* Yo = GI->Pilotos.FindByPredicate([](const FPilotoCampeonato& P) { return P.bJugador; });
		const int32 Puesto = Yo ? Yo->UltimoPuesto : 0;
		if (Puesto > 0) { InOutPos = Puesto; }
		T = FString::Printf(TEXT("RONDA %d/%d  \u00B7  %d.\u00BA  \u00B7  +%d PUNTOS\n\n"), GI->Ronda, GI->NumRondas, Puesto, UCarreraGameInstance::PuntosPorPuesto(Puesto));
		const TArray<int32> Gen = GI->ClasificacionGeneral();
		for (int32 k = 0; k < Gen.Num(); ++k)
		{
			const FPilotoCampeonato& P = GI->Pilotos[Gen[k]];
			const FString Gano = P.UltimoPuesto > 0 ? FString::Printf(TEXT("(%d.\u00BA)"), P.UltimoPuesto) : FString();
			T += FString::Printf(TEXT("%s%2d  %-4s %-13s %6s %4d\n"), P.bJugador ? TEXT("\u25BA") : TEXT(" "), k + 1, *P.Nombre, *Equipo(P.Coche), *Gano, P.Puntos);
		}
	}
	TxtResultados->SetFont(FCoreStyle::GetDefaultFontStyle("Mono", 15));
	TxtResultados->SetText(FText::FromString(T.TrimEnd()));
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
		// la fila propia en blanco (texto oscuro); el resto alterna un velo muy suave
		const FLinearColor Oscuro(0.02f, 0.03f, 0.06f);
		F.Fondo->SetBrushColor(bYo ? FLinearColor(0.93f, 0.95f, 0.98f, 0.97f) : FLinearColor(1.f, 1.f, 1.f, f % 2 == 0 ? 0.035f : 0.f));
		F.CajaPos->SetBrushColor(i == 0 ? FLinearColor(1.f, 0.78f, 0.1f) : FLinearColor::Transparent);
		F.Pos->SetColorAndOpacity(FSlateColor(i == 0 ? Oscuro : (bYo ? Oscuro : Blanco)));
		F.Nombre->SetColorAndOpacity(FSlateColor(bYo ? Oscuro : Blanco));
		F.Diferencia->SetColorAndOpacity(FSlateColor(bYo ? Oscuro : FLinearColor(0.85f, 0.88f, 0.93f)));
		F.Pos->SetText(FText::AsNumber(i + 1));
		F.Franja->SetBrushColor(C->ColorEquipo);
		{
			Escuderias::FPiezas Pz{ F.EmblemaFondo, F.EmblemaBanda, F.EmblemaCodigo };
			Escuderias::Pintar(Pz, Escuderias::De(C->GetClass()->GetName()));
		}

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
		F.Dorsal->SetColorAndOpacity(FSlateColor(bYo ? FLinearColor(0.25f, 0.3f, 0.4f) : FLinearColor(0.5f, 0.55f, 0.63f)));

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

void UHUDCarreraWidget::ActualizarLluvia(float Dt, float Kmh)
{
	// trazos: caen inclinados; con velocidad se inclinan mas y se alargan (el aire los empuja hacia atras)
	const float Rapidez = FMath::Clamp(Kmh / 250.f, 0.f, 1.f);
	const float Angulo = 14.f + 22.f * Rapidez;
	const FVector2D Dir(FMath::Sin(FMath::DegreesToRadians(Angulo)), FMath::Cos(FMath::DegreesToRadians(Angulo)));
	for (int32 k = 0; k < TrazosLluvia.Num(); ++k)
	{
		FVector4& D = DatosTrazos[k];
		const float Vel = D.Z * (1.6f + 1.4f * Rapidez);   // pantallas por segundo
		D.X += Dir.X * Vel * Dt * (TamPantalla.Y / FMath::Max(TamPantalla.X, 1.f));
		D.Y += Dir.Y * Vel * Dt;
		if (D.Y > 1.08f || D.X > 1.08f)
		{
			D.Y = FMath::FRandRange(-0.15f, 0.f);
			D.X = FMath::FRandRange(-0.2f, 1.f);
		}
		const float Largo = D.W * (1.f + 1.2f * Rapidez);
		SlotsTrazos[k]->SetPosition(FVector2D(D.X * TamPantalla.X, D.Y * TamPantalla.Y));
		SlotsTrazos[k]->SetSize(FVector2D(1.6f, Largo));
		TrazosLluvia[k]->SetRenderTransformAngle(-Angulo);
		TrazosLluvia[k]->SetBrushColor(FLinearColor(0.82f, 0.88f, 1.f, 0.10f + 0.08f * (k % 3)));
	}
	// gotas en la lente: aparecen, se quedan un rato y se van; rapido, el viento las arrastra hacia fuera
	for (int32 k = 0; k < GotasPantalla.Num(); ++k)
	{
		FVector4& D = DatosGotas[k];
		D.Z += Dt * (1.f + 1.5f * Rapidez);
		if (D.Z >= D.W)
		{
			D = FVector4(FMath::FRand(), FMath::FRandRange(0.f, 0.85f), 0.f, FMath::FRandRange(1.2f, 3.2f));
		}
		if (D.Z < 0.f)
		{
			GotasPantalla[k]->SetBrushColor(FLinearColor(0.7f, 0.78f, 0.9f, 0.f));
			GotasPantalla[k]->SetRenderOpacity(0.f);
			continue;
		}
		// deslizar: hacia abajo despacio y, con velocidad, hacia los lados
		D.Y += Dt * (0.015f + 0.08f * Rapidez);
		D.X += Dt * (D.X - 0.5f) * 0.6f * Rapidez;
		const float T = D.Z / D.W;
		const float Alfa = FMath::Min(T / 0.08f, 1.f) * (1.f - FMath::SmoothStep(0.6f, 1.f, T));
		GotasPantalla[k]->SetBrushColor(FLinearColor(0.7f, 0.78f, 0.9f, 0.16f));
		GotasPantalla[k]->SetRenderOpacity(Alfa);
		SlotsGotas[k]->SetPosition(FVector2D(D.X * TamPantalla.X, D.Y * TamPantalla.Y));
	}
}

void UHUDCarreraWidget::RadioEquipo(const TCHAR* Nombre)
{
	// en pantalla dividida suena una vez (la del primer jugador); si ya hay un mensaje sonando, se descarta
	if (!GetWorld() || GetOwningPlayer() != GetWorld()->GetFirstPlayerController() || (RadioActual && RadioActual->IsPlaying()))
	{
		return;
	}
	const FString Ruta = FString::Printf(TEXT("/Game/JuegoCarreras/Audio/%s.%s"), Nombre, Nombre);
	if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Ruta))
	{
		RadioActual = UGameplayStatics::SpawnSound2D(this, S, 0.9f * AjustesJuego::Volumen(AjustesJuego::EOpcion::VolumenRadio), 1.f, 0.f, nullptr, false, false);
	}
}

// ---------------------------------------------------------------- repeticion

void UHUDCarreraWidget::AlPulsarRepeticion()
{
	ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	AReproductorCarrera* Rep = GM ? GM->GetReproductor() : nullptr;
	if (!Rep)
	{
		return;
	}
	Rep->Empezar(Cast<ACarreraVehiculo>(GetOwningPlayerPawn()));
	if (!Rep->EstaReproduciendo())
	{
		return;
	}
	// se esconde todo el HUD menos la lluvia y la capa de la repeticion
	VisibilidadAntesRep.Reset();
	for (UWidget* W : RaizHUD->GetAllChildren())
	{
		if (W == PanelRepeticion || TrazosLluvia.Contains(W) || GotasPantalla.Contains(W))
		{
			continue;
		}
		VisibilidadAntesRep.Add(W, W->GetVisibility());
		W->SetVisibility(ESlateVisibility::Collapsed);
	}
	PanelRepeticion->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	bEnRepeticionHUD = true;
}

void UHUDCarreraWidget::AlPulsarSalirRepeticion()
{
	ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	if (AReproductorCarrera* Rep = GM ? GM->GetReproductor() : nullptr)
	{
		Rep->Terminar();
	}
	for (const TPair<TObjectPtr<UWidget>, ESlateVisibility>& P : VisibilidadAntesRep)
	{
		if (P.Key)
		{
			P.Key->SetVisibility(P.Value);
		}
	}
	VisibilidadAntesRep.Reset();
	PanelRepeticion->SetVisibility(ESlateVisibility::Collapsed);
	bEnRepeticionHUD = false;
}

void UHUDCarreraWidget::AlPulsarCocheAnterior()
{
	ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	if (AReproductorCarrera* Rep = GM ? GM->GetReproductor() : nullptr) { Rep->CambiarFoco(-1); }
}

void UHUDCarreraWidget::AlPulsarCocheSiguiente()
{
	ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
	if (AReproductorCarrera* Rep = GM ? GM->GetReproductor() : nullptr) { Rep->CambiarFoco(1); }
}

void UHUDCarreraWidget::ActualizarRepeticion(AReproductorCarrera* Rep)
{
	if (!Rep || !Rep->EstaReproduciendo())
	{
		AlPulsarSalirRepeticion();
		return;
	}
	const float Ahora = GetWorld()->GetRealTimeSeconds();
	PuntoRep->SetBrushColor(FLinearColor(1.f, 0.1f, 0.12f, FMath::Fmod(Ahora, 1.f) < 0.6f ? 1.f : 0.25f));
	TxtPlanoRep->SetText(FText::FromString(Rep->GetNombrePlano()));
	if (const ACarreraVehiculo* F = Rep->GetFoco())
	{
		ACarreraGameMode* GM = Cast<ACarreraGameMode>(UGameplayStatics::GetGameMode(this));
		const FString Piloto = F->NombrePiloto.IsEmpty() ? FString(TEXT("TÚ")) : F->NombrePiloto.ToUpper();
		TxtFocoRep->SetText(FText::FromString(FString::Printf(TEXT("P%d   %s   ·   %d KM/H"),
			GM ? GM->GetPosicion(F) : 0, *Piloto, FMath::RoundToInt(F->GetVelocidadKmh()))));
	}
	SlotBarraRep->SetSize(FVector2D(FMath::Max(0.f, TamPantalla.X - 72.f) * Rep->GetProgreso(), 4.f));
}

void UHUDCarreraWidget::ActualizarBanderas(ACarreraGameMode* GM, ACarreraVehiculo* Yo)
{
	const int32 Estado = GM->GetEstadoSafetyCar();
	float Dist = 0.f;
	const bool bAmarilla = Estado == 0 && !Yo->bCarreraTerminada && GM->HayAmarilla(Yo, &Dist);
	const FLinearColor Amarillo(1.f, 0.82f, 0.f);
	const FLinearColor Verde(0.1f, 0.85f, 0.3f);
	const bool bLatido = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.8f) < 0.5f;
	if (Estado != EstadoSCAntes)
	{
		if (Estado == 1)
		{
			RadioEquipo(TEXT("Radio_SafetyCar"));
			Notificar(TEXT("SAFETY CAR"), TEXT("Prohibido adelantar: ponte en fila detrás"), Amarillo, TEXT("SC"), 4.f);
		}
		EstadoSCAntes = Estado;
	}
	if (bAmarilla && !bAmarillaAntes && Estado == 0)
	{
		RadioEquipo(TEXT("Radio_Amarilla"));
	}
	bAmarillaAntes = bAmarilla;

	// meta: bandera a cuadros (rayas blancas y negras que se mueven) y vuelta de honor
	if (Yo->bCarreraTerminada)
	{
		PanelBandera->SetVisibility(ESlateVisibility::HitTestInvisible);
		HuecoBandera->SetVisibility(ESlateVisibility::HitTestInvisible);
		RayasBandera->SetVisibility(ESlateVisibility::HitTestInvisible);
		TxtBanderaInfo->SetVisibility(ESlateVisibility::Collapsed);
		const int32 FaseC = FMath::FloorToInt(GetWorld()->GetTimeSeconds() * 5.f);
		for (int32 k = 0; k < Rayas.Num(); ++k)
		{
			Rayas[k]->SetBrushColor(((k + FaseC) % 2 == 0) ? FLinearColor(0.95f, 0.95f, 0.95f) : FLinearColor(0.02f, 0.02f, 0.02f, 0.95f));
		}
		const FLinearColor BlancoC(0.95f, 0.95f, 0.97f);
		FranjaBandera->SetBrushColor(bLatido ? BlancoC : FLinearColor(0.05f, 0.05f, 0.06f));
		InsigniaBandera->SetBrushColor(bLatido ? BlancoC : FLinearColor(0.75f, 0.75f, 0.78f));
		TxtInsigniaBandera->SetText(FText::FromString(FString::Printf(TEXT("P%d"), GM->GetPosicion(Yo))));
		TxtBandera->SetText(FText::FromString(TEXT("BANDERA A CUADROS")));
		TxtBandera->SetColorAndOpacity(FSlateColor(BlancoC));
		TxtBanderaDetalle->SetText(FText::FromString(TEXT("CARRERA TERMINADA  ·  VUELTA DE HONOR")));
		TxtBanderaDetalle->SetColorAndOpacity(FSlateColor(FLinearColor(0.8f, 0.82f, 0.86f)));
		return;
	}
	if (Estado == 0 && !bAmarilla)
	{
		PanelBandera->SetVisibility(ESlateVisibility::Collapsed);
		HuecoBandera->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	PanelBandera->SetVisibility(ESlateVisibility::HitTestInvisible);
	HuecoBandera->SetVisibility(ESlateVisibility::HitTestInvisible);
	const bool bConSC = Estado == 1 || Estado == 2;
	// con retrovisor: sin franja de rayas ni tercera linea (el puesto pasa a la linea de detalle)
	RayasBandera->SetVisibility(bConSC && !bAvisosCompactos ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	TxtBanderaInfo->SetVisibility(bConSC && !bAvisosCompactos ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bAvisosCompactos != bBanderaCompactaAplicada)
	{
		bBanderaCompactaAplicada = bAvisosCompactos;
		FSlateFontInfo F = TxtBandera->GetFont();
		F.Size = bAvisosCompactos ? 18 : 24;
		TxtBandera->SetFont(F);
		FSlateFontInfo D = TxtBanderaDetalle->GetFont();
		D.Size = bAvisosCompactos ? 11 : 13;
		TxtBanderaDetalle->SetFont(D);
		FSlateFontInfo I = TxtInsigniaBandera->GetFont();
		I.Size = bAvisosCompactos ? 16 : 22;
		TxtInsigniaBandera->SetFont(I);
		if (USizeBox* TamIns = Cast<USizeBox>(InsigniaBandera->GetParent()))
		{
			TamIns->SetWidthOverride(bAvisosCompactos ? 40.f : 58.f);
			TamIns->SetHeightOverride(bAvisosCompactos ? 40.f : 58.f);
		}
	}
	if (bConSC)
	{
		// rayas amarillas y negras que "avanzan" de izquierda a derecha
		const int32 Fase = FMath::FloorToInt(GetWorld()->GetTimeSeconds() * 6.f);
		for (int32 k = 0; k < Rayas.Num(); ++k)
		{
			Rayas[k]->SetBrushColor(((k + Fase) % 2 == 0) ? Amarillo : FLinearColor(0.05f, 0.05f, 0.06f, 0.9f));
		}
	}
	if (Estado == 3)
	{
		FranjaBandera->SetBrushColor(Verde);
		InsigniaBandera->SetBrushColor(Verde);
		TxtInsigniaBandera->SetText(FText::FromString(TEXT("GO")));
		TxtBandera->SetText(FText::FromString(TEXT("BANDERA VERDE")));
		TxtBandera->SetColorAndOpacity(FSlateColor(Verde));
		TxtBanderaDetalle->SetText(FText::FromString(TEXT("PISTA LIBRE  ·  ¡A CORRER!")));
		return;
	}
	FranjaBandera->SetBrushColor(bLatido ? Amarillo : Amarillo * 0.35f);
	InsigniaBandera->SetBrushColor(bLatido || !bConSC ? Amarillo : Amarillo * 0.75f);
	TxtBandera->SetColorAndOpacity(FSlateColor(Amarillo));
	if (bConSC)
	{
		TxtInsigniaBandera->SetText(FText::FromString(TEXT("SC")));
		// tu velocidad frente al limite y tu puesto en la fila
		const float Limite = GM->GetLimiteSafetyCarKmh(Yo);
		const float Kmh = Yo->GetVelocidadKmh();
		const int32 Puesto = GM->GetPosicion(Yo);
		FString Info = FString::Printf(TEXT("EN FILA: P%d"), Puesto);
		if (Limite > 0.f && Limite < 200.f)
		{
			Info += FString::Printf(TEXT("   ·   TU VELOCIDAD %d / %d KM/H"), FMath::RoundToInt(Kmh), FMath::RoundToInt(Limite));
		}
		TxtBanderaInfo->SetText(FText::FromString(Info));
		TxtBanderaInfo->SetColorAndOpacity(FSlateColor(Limite > 0.f && Kmh > Limite + 5.f ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.62f, 0.68f, 0.76f)));
	}
	if (Estado == 1)
	{
		const float Limite = GM->GetLimiteSafetyCarKmh(Yo);
		TxtBandera->SetText(FText::FromString(TEXT("SAFETY CAR")));
		FString Det = Limite > 0.f && Limite < 200.f
			? FString::Printf(TEXT("NO ADELANTAR  ·  MÁXIMO %d KM/H"), FMath::RoundToInt(Limite))
			: FString(TEXT("NO ADELANTAR  ·  MANTÉN LA FILA"));
		if (bAvisosCompactos)
		{
			Det += FString::Printf(TEXT("  ·  P%d"), GM->GetPosicion(Yo));
		}
		TxtBanderaDetalle->SetText(FText::FromString(Det));
		TxtBanderaDetalle->SetColorAndOpacity(FSlateColor(bAvisosCompactos && Limite > 0.f && Yo->GetVelocidadKmh() > Limite + 5.f ? FLinearColor(1.f, 0.35f, 0.25f) : FLinearColor(0.8f, 0.82f, 0.86f)));
	}
	else if (Estado == 2)
	{
		TxtBandera->SetText(FText::FromString(TEXT("SAFETY CAR ENTRA")));
		TxtBanderaDetalle->SetText(FText::FromString(TEXT("ESTA VUELTA  ·  PREPÁRATE PARA RELANZAR")));
	}
	else
	{
		TxtInsigniaBandera->SetText(FText::FromString(TEXT("!")));
		TxtBandera->SetText(FText::FromString(TEXT("BANDERA AMARILLA")));
		TxtBanderaDetalle->SetText(FText::FromString(Dist > 20.f
			? FString::Printf(TEXT("INCIDENTE A %d M  ·  LEVANTA EL PIE"), FMath::RoundToInt(Dist / 10.f) * 10)
			: FString(TEXT("ZONA DE INCIDENTE  ·  NO ADELANTAR"))));
	}
}


void UHUDCarreraWidget::CerrarSector(int32 S, float T)
{
	if (!CajasSector.IsValidIndex(S) || T <= 0.f)
	{
		return;
	}
	// morado: mejor marca personal del sector; verde: mejor que la vuelta anterior; amarillo: mas lento
	FLinearColor Fondo(1.f, 1.f, 1.f, 0.14f);
	FLinearColor Letra = FLinearColor::White;
	if (SectorMejor[S] > 0.f)
	{
		if (T < SectorMejor[S] - 0.0005f)
		{
			Fondo = FLinearColor(0.55f, 0.15f, 0.95f, 0.95f);
		}
		else if (SectorAnterior[S] > 0.f && T < SectorAnterior[S])
		{
			Fondo = FLinearColor(0.1f, 0.8f, 0.3f, 0.95f);
			Letra = FLinearColor(0.01f, 0.06f, 0.02f);
		}
		else
		{
			Fondo = FLinearColor(1.f, 0.78f, 0.05f, 0.95f);
			Letra = FLinearColor(0.08f, 0.06f, 0.f);
		}
	}
	SectorMejor[S] = SectorMejor[S] > 0.f ? FMath::Min(SectorMejor[S], T) : T;
	SectorAnterior[S] = T;
	CajasSector[S]->SetBrushColor(Fondo);
	TxtSectores[S]->SetColorAndOpacity(FSlateColor(Letra));
	TxtSectores[S]->SetText(FText::FromString(FString::Printf(TEXT("S%d  %.3f"), S + 1, T)));
}

void UHUDCarreraWidget::ActualizarSectores(ACarreraGameMode* GM, ACarreraVehiculo* V)
{
	const float Largo = GM->GetLongitudVuelta();
	if (!GM->HaDadoSalida() || V->VueltaActual < 1 || V->bCarreraTerminada || Largo <= 0.f || CajasSector.Num() < 3)
	{
		return;
	}
	const float T = V->GetTiempoVueltaActual();
	if (V->VueltaActual != VueltaSectores)
	{
		// vuelta nueva: sectores en blanco y perfil de tiempos vacio
		VueltaSectores = V->VueltaActual;
		SectorActual = 0;
		InicioSector = 0.f;
		IndicePerfil = -1;
		PerfilActual.Init(-1.f, PuntosPerfil + 1);
		for (int32 k = 0; k < 3; ++k)
		{
			CajasSector[k]->SetBrushColor(FLinearColor(1.f, 1.f, 1.f, 0.08f));
			TxtSectores[k]->SetColorAndOpacity(FSlateColor(FLinearColor(0.55f, 0.6f, 0.68f)));
			TxtSectores[k]->SetText(FText::FromString(FString::Printf(TEXT("S%d"), k + 1)));
		}
	}
	const float Frac = FMath::Clamp((GM->GetProgresoPublico(V) - (V->VueltaActual - 1) * Largo) / Largo, 0.f, 0.999f);
	const int32 Idx = FMath::FloorToInt(Frac * PuntosPerfil);
	// solo hacia delante (un trompo no reescribe el perfil)
	if (Idx > IndicePerfil && Idx - IndicePerfil < PuntosPerfil / 4)
	{
		for (int32 k = IndicePerfil + 1; k <= Idx; ++k)
		{
			PerfilActual[k] = T;
		}
		IndicePerfil = Idx;
	}
	while (SectorActual < 2 && IndicePerfil >= 0 && (float)IndicePerfil / PuntosPerfil >= (SectorActual + 1) / 3.f)
	{
		CerrarSector(SectorActual, T - InicioSector);
		InicioSector = T;
		++SectorActual;
	}
	// delta frente a la mejor vuelta en el mismo punto
	if (PerfilMejor.Num() == PuntosPerfil + 1 && IndicePerfil > 2)
	{
		const float Delta = T - PerfilMejor[IndicePerfil];
		const bool bMejor = Delta < 0.f;
		TxtDelta->SetText(FText::FromString(FString::Printf(TEXT("%s%.3f"), bMejor ? TEXT("-") : TEXT("+"), FMath::Abs(Delta))));
		TxtDelta->SetColorAndOpacity(FSlateColor(bMejor ? FLinearColor(0.01f, 0.06f, 0.02f) : FLinearColor::White));
		FondoDelta->SetBrushColor(bMejor ? FLinearColor(0.1f, 0.85f, 0.35f, 0.95f) : FLinearColor(0.9f, 0.12f, 0.1f, 0.9f));
	}
	else
	{
		TxtDelta->SetText(FText::GetEmpty());
		FondoDelta->SetBrushColor(FLinearColor::Transparent);
	}
}
