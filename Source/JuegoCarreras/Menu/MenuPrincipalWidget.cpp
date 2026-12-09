#include "Menu/MenuPrincipalWidget.h"
#include "Menu/ExhibidorCoche.h"
#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "UI/EstiloUI.h"
#include "Core/AjustesGraficos.h"
#include "UI/AjustesWidget.h"

#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "EngineUtils.h"
#include "Kismet/KismetSystemLibrary.h"
#include "UnrealClient.h"
#include "Misc/CommandLine.h"

using namespace EstiloUI;

namespace
{
	// Paleta del menu: fondo casi negro, acento cian de neon (como el velocimetro) y naranja para la accion principal
	const FLinearColor CianOscuro(0.f, 0.36f, 0.52f, 0.94f);
	const FLinearColor FondoFila(0.035f, 0.04f, 0.055f, 0.78f);
	const FLinearColor ColorTecla(0.86f, 0.89f, 0.93f);
	constexpr float Inclinacion = -12.f;   // grados de inclinacion de los paneles (aspecto de velocidad)

	void Inclinar(UWidget* W, float Grados = Inclinacion)
	{
		FWidgetTransform T;
		T.Shear = FVector2D(Grados, 0.f);
		W->SetRenderTransform(T);
		W->SetRenderTransformPivot(FVector2D(0.5f, 0.5f));
	}

	UCanvasPanelSlot* Colocar(UCanvasPanel* Lienzo, UWidget* W, const FAnchors& Anclas, const FVector2D& Alineacion, const FMargin& Offsets, bool bAuto)
	{
		UCanvasPanelSlot* S = Lienzo->AddChildToCanvas(W);
		S->SetAnchors(Anclas);
		S->SetAlignment(Alineacion);
		S->SetOffsets(Offsets);
		S->SetAutoSize(bAuto);
		return S;
	}

	USizeBox* Tamano(UWidgetTree* Arbol, UWidget* Contenido, float Ancho, float Alto = 0.f)
	{
		USizeBox* S = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
		if (Alto > 0.f) { S->SetHeightOverride(Alto); }
		S->AddChild(Contenido);
		return S;
	}

	UBorder* Caja(UWidgetTree* Arbol, const FLinearColor& Color, float Radio, const FMargin& Relleno)
	{
		UBorder* B = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Radio));
		B->SetBrushColor(Color);
		B->SetPadding(Relleno);
		return B;
	}

	void Apilar(UVerticalBox* V, UWidget* W, float Abajo, EHorizontalAlignment H = HAlign_Fill)
	{
		UVerticalBoxSlot* S = V->AddChildToVerticalBox(W);
		S->SetPadding(FMargin(0.f, 0.f, 0.f, Abajo));
		S->SetHorizontalAlignment(H);
	}

	UHorizontalBoxSlot* Poner(UHorizontalBox* H, UWidget* W, float Derecha = 0.f)
	{
		UHorizontalBoxSlot* S = H->AddChildToHorizontalBox(W);
		S->SetVerticalAlignment(VAlign_Center);
		S->SetPadding(FMargin(0.f, 0.f, Derecha, 0.f));
		return S;
	}

	/** Tecla dibujada como un "keycap" claro con letra oscura. */
	UWidget* TeclaCap(UWidgetTree* Arbol, const TCHAR* Letra, int32 Tam = 13)
	{
		UBorder* B = Caja(Arbol, ColorTecla, 4.f, FMargin(7.f, 1.f));
		UTextBlock* T = Texto(Arbol, FText::FromString(Letra), Tam, FLinearColor(0.04f, 0.05f, 0.07f));
		T->SetShadowColorAndOpacity(FLinearColor::Transparent);
		B->SetContent(T);
		return B;
	}

	/** Boton pequeno de flecha < > (transparente, se ilumina en cian). */
	UButton* BotonFlecha(UWidgetTree* Arbol, const TCHAR* Simbolo)
	{
		UButton* B = Arbol->ConstructWidget<UButton>(UButton::StaticClass());
		FButtonStyle S;
		S.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.f, 0.f, 0.12f), 4.f));
		S.SetHovered(FSlateRoundedBoxBrush(FLinearColor(1.f, 0.16f, 0.11f, 0.8f), 4.f));
		S.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.7f, 0.1f, 0.07f, 0.9f), 4.f));
		S.SetNormalPadding(FMargin(12.f, 2.f));
		S.SetPressedPadding(FMargin(12.f, 3.f, 12.f, 1.f));
		B->SetStyle(S);
		UTextBlock* T = Texto(Arbol, FText::FromString(Simbolo), 20, RojoCarrera);
		T->SetShadowColorAndOpacity(FLinearColor::Transparent);
		B->AddChild(T);
		return B;
	}

	int32 Ciclar(int32 Valor, int32 Delta, int32 Num)
	{
		return Num > 0 ? ((Valor + Delta) % Num + Num) % Num : 0;
	}
}

UCarreraGameInstance* UMenuPrincipalWidget::GetGI() const
{
	return Cast<UCarreraGameInstance>(GetGameInstance());
}

void UMenuPrincipalWidget::DatosEquipo(const FText& NombreCoche, FString& Equipo, FString& Modelo, FLinearColor& Color)
{
	FString N = NombreCoche.ToString().Replace(TEXT("F1 "), TEXT("")).TrimStartAndEnd();
	int32 Esp = INDEX_NONE;
	if (N.FindLastChar(TEXT(' '), Esp))
	{
		Equipo = N.Left(Esp).ToUpper();
		Modelo = N.Mid(Esp + 1).ToUpper();
	}
	else
	{
		Equipo = N.ToUpper();
		Modelo = TEXT("PROTOTIPO");
	}
	// color de acento de cada equipo (para la interfaz y las luces del estudio)
	Color = Escuderias::Acento(Escuderias::De(N));
}

// ------------------------------------------------------------------ Ajustes de la carrera

void UMenuPrincipalWidget::CrearFilas()
{
	auto GI = [this]() { return GetGI(); };
	auto Siempre = []() { return true; };
	auto Rapida = [GI]() { return !GI()->bModoCampeonato; };

	// modo: carrera suelta o campeonato de 3, 5 u 8 rondas (con puntos de la F1 y clasificacion)
	Filas.Add({ FText::FromString(TEXT("MODO")),
		[this, GI](int32 D)
		{
			static const int32 Rondas[] = { 0, 3, 5, 8 };
			int32 Actual = 0;
			for (int32 k = 1; k < 4; ++k) { if (GI()->bModoCampeonato && GI()->NumRondas == Rondas[k]) { Actual = k; } }
			Actual = GI()->Jugadores > 1 ? 0 : Ciclar(Actual, D, 4);
			GI()->bModoCampeonato = Actual > 0;
			if (Actual > 0)
			{
				GI()->NumRondas = Rondas[Actual];
				GI()->Jugadores = 1;
			}
			Refrescar(false);
		},
		[GI]() { return FText::FromString(GI()->bModoCampeonato ? FString::Printf(TEXT("CAMPEONATO  ·  %d RONDAS"), GI()->NumRondas) : FString(TEXT("CARRERA RÁPIDA"))); },
		Siempre });

	Filas.Add({ FText::FromString(TEXT("CLASIFICACIÓN")),
		[this, GI](int32 D) { GI()->bConClasificacion = !GI()->bConClasificacion; Refrescar(false); },
		[GI]() { return FText::FromString(GI()->bConClasificacion ? TEXT("SÍ  ·  DECIDE LA PARRILLA") : TEXT("NO  ·  SALIDA POR PUNTOS")); },
		[GI]() { return GI()->bModoCampeonato; } });

	Filas.Add({ FText::FromString(TEXT("CIRCUITO")),
		[this, GI](int32 D) { GI()->PistaSeleccionada = Ciclar(GI()->PistaSeleccionada, D, GI()->Pistas.Num()); Refrescar(false); },
		[GI]() { return GI()->GetPistaActual().Nombre; }, Siempre });

	Filas.Add({ FText::FromString(TEXT("VUELTAS")),
		[this, GI](int32 D) { GI()->Vueltas = FMath::Clamp(GI()->Vueltas + D, 1, 10); Refrescar(false); },
		[GI]() { return FText::AsNumber(GI()->Vueltas); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("HORA DE SALIDA")),
		[this, GI](int32 D) { GI()->Hora = static_cast<EHoraDelDia>(Ciclar(static_cast<int32>(GI()->Hora), D, 4)); Refrescar(false); },
		[GI]() { return GI()->bModoCampeonato ? FText::FromString(TEXT("CAMBIA EN CADA RONDA")) : UCarreraGameInstance::NombreHora(GI()->Hora).ToUpper(); }, Rapida });

	Filas.Add({ FText::FromString(TEXT("CLIMA")),
		[this, GI](int32 D) { GI()->bLluvia = !GI()->bLluvia; Refrescar(false); },
		[GI]() { return FText::FromString(GI()->bModoCampeonato ? TEXT("VARIABLE  ·  PUEDE LLOVER") : GI()->bLluvia ? TEXT("LLUVIA  ·  PISTA MOJADA") : TEXT("SECO")); }, Rapida });

	Filas.Add({ FText::FromString(TEXT("RIVALES IA")),
		[this, GI](int32 D) { GI()->Bots = FMath::Clamp(GI()->Bots + D, 0, GI()->GetMaxBots()); Refrescar(false); },
		[GI]() { return GI()->Bots > 0 ? FText::FromString(FString::Printf(TEXT("%d  ·  PARRILLA DE %d"), GI()->Bots, GI()->Bots + GI()->Jugadores))
			: FText::FromString(TEXT("NINGUNO")); }, Rapida });

	Filas.Add({ FText::FromString(TEXT("DIFICULTAD IA")),
		[this, GI](int32 D) { GI()->DificultadIA = Ciclar(GI()->DificultadIA, D, UCarreraGameInstance::NumDificultades); Refrescar(false); },
		[GI]() { return UCarreraGameInstance::NombreDificultad(GI()->DificultadIA); }, [GI]() { return GI()->Bots > 0 || GI()->bModoCampeonato; } });

	Filas.Add({ FText::FromString(TEXT("CAJA DE CAMBIOS")),
		[this, GI](int32 D) { GI()->bCambioManual = !GI()->bCambioManual; Refrescar(false); },
		[GI]() { return FText::FromString(GI()->bCambioManual ? TEXT("MANUAL  (LEVAS)") : TEXT("AUTOMÁTICA")); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("CÁMARA")),
		[this, GI](int32 D)
		{
			int32 C = Ciclar(GI()->CamaraInicial, D, ACarreraVehiculo::NumModosCamara);
			while (!ACarreraVehiculo::ModoActivo(C)) { C = Ciclar(C, D == 0 ? 1 : D, ACarreraVehiculo::NumModosCamara); }
			GI()->CamaraInicial = C;
			Refrescar(false);
		},
		[GI]() { return ACarreraVehiculo::NombreModoCamara(GI()->CamaraInicial); }, Siempre });
}

void UMenuPrincipalWidget::RangoFilas(int32& Desde, int32& Hasta) const
{
	Desde = 0;
	Hasta = Filas.Num();
}

void UMenuPrincipalWidget::AbrirAjustes(int32 Categoria)
{
	if (!AjustesMenu)
	{
		return;
	}
	AjustesMenu->SetVisibility(ESlateVisibility::Visible);
	AjustesMenu->Abrir(Categoria);
}

void UMenuPrincipalWidget::CerrarAjustes()
{
	if (AjustesMenu)
	{
		AjustesMenu->SetVisibility(ESlateVisibility::Collapsed);
	}
	Refrescar(false);   // la caja de cambios se puede haber cambiado alli
	SetKeyboardFocus();
}

void UMenuPrincipalWidget::IrAGraficos() { AbrirAjustes(0); }

void UMenuPrincipalWidget::ActivarInicio(int32 Opcion)
{
	UCarreraGameInstance* GI = GetGI();
	switch (Opcion)
	{
	case 0:   // carrera rapida: 1 o 2 jugadores
		if (GI) { GI->bModoCampeonato = false; }
		MostrarPagina(0);
		break;
	case 1:   // campeonato: un jugador, directo al garaje
		FijarJugadores(1);
		if (GI)
		{
			GI->bModoCampeonato = true;
			if (GI->NumRondas <= 0) { GI->NumRondas = 5; }
		}
		MostrarPagina(1);
		break;
	case 2: AbrirAjustes(0); break;
	case 3: AbrirAjustes(2); break;
	default: Salir(); break;
	}
}

void UMenuPrincipalWidget::AlClicInicio()
{
	for (int32 k = 0; k < ElementosInicio.Num(); ++k)
	{
		if (ElementosInicio[k].Boton->IsHovered())
		{
			SelInicio = k;
			ActivarInicio(k);
			return;
		}
	}
}

UWidget* UMenuPrincipalWidget::CrearFilaVisual(int32 Indice)
{
	// Mosaico redondeado: [acento] ETIQUETA .......  <  VALOR  >
	UBorder* Fondo = Caja(WidgetTree, FLinearColor(0.03f, 0.035f, 0.05f, 0.82f), 10.f, FMargin(0.f, 0.f, 10.f, 0.f));
	UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Fondo->SetContent(H);

	UBorder* Acento = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.12f), 3.f, FMargin(0.f));
	UHorizontalBoxSlot* SA = H->AddChildToHorizontalBox(Tamano(WidgetTree, Acento, 5.f));
	SA->SetVerticalAlignment(VAlign_Fill);
	SA->SetPadding(FMargin(8.f, 10.f, 16.f, 10.f));

	UTextBlock* Etiqueta = Texto(WidgetTree, Filas[Indice].Etiqueta, 14, Gris);
	Etiqueta->SetShadowColorAndOpacity(FLinearColor::Transparent);
	Poner(H, Tamano(WidgetTree, Etiqueta, 150.f), 4.f);

	UButton* Menos = BotonFlecha(WidgetTree, TEXT("<"));
	Menos->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicMenos);
	Poner(H, Menos);

	UTextBlock* Valor = Texto(WidgetTree, FText::GetEmpty(), 18);
	Valor->SetShadowColorAndOpacity(FLinearColor::Transparent);
	Valor->SetJustification(ETextJustify::Center);
	UHorizontalBoxSlot* SV = Poner(H, Valor);
	SV->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SV->SetHorizontalAlignment(HAlign_Center);

	UButton* Mas = BotonFlecha(WidgetTree, TEXT(">"));
	Mas->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicMas);
	Poner(H, Mas);

	FondosFila.Add(Fondo);
	AcentosFila.Add(Acento);
	EtiquetasFila.Add(Etiqueta);
	ValoresFila.Add(Valor);
	BotonesMenos.Add(Menos);
	BotonesMas.Add(Mas);
	return Tamano(WidgetTree, Fondo, 640.f, 50.f);
}

// ------------------------------------------------------------------ Construccion

void UMenuPrincipalWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);

	UCanvasPanel* Lienzo = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Lienzo;
	UCarreraGameInstance* GI = GetGI();

	// --- Sombra suave a la izquierda y franja oscura abajo, para leer el texto sobre el estudio
	{
		constexpr int32 NumCapas = 20;
		for (int32 i = 0; i < NumCapas; ++i)
		{
			UBorder* Sombra = Caja(WidgetTree, FLinearColor(0.f, 0.f, 0.01f, 0.04f), 0.f, FMargin(0.f));
			Sombra->SetVisibility(ESlateVisibility::HitTestInvisible);
			Colocar(Lienzo, Sombra, FAnchors(0.f, 0.f, 0.f, 1.f), FVector2D::ZeroVector, FMargin(0.f, 0.f, 760.f - i * 16.f, 0.f), false);
			UBorder* Suelo = Caja(WidgetTree, FLinearColor(0.f, 0.f, 0.01f, 0.05f), 0.f, FMargin(0.f));
			Suelo->SetVisibility(ESlateVisibility::HitTestInvisible);
			Colocar(Lienzo, Suelo, FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 330.f - i * 9.f), false);
		}
	}

	// --- Cabecera: marca a la izquierda y pestanas de las dos pantallas
	{
		UVerticalBox* Marca = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Apilar(Marca, Texto(WidgetTree, FText::FromString(TEXT("CAMPEONATO DE MONOPLAZAS")), 13, RojoCarrera), 0.f);
		UTextBlock* Titulo = Texto(WidgetTree, FText::FromString(TEXT("GRAN PREMIO")), 44);
		Titulo->SetShadowOffset(FVector2D(3.f, 3.f));
		Inclinar(Titulo);
		Apilar(Marca, Titulo, 0.f);
		Colocar(Lienzo, Marca, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FMargin(56.f, 30.f, 0.f, 0.f), true);
		MarcaCabecera = Marca;

		UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const TCHAR* Nombres[3] = { TEXT("01   JUGADORES"), TEXT("02   MONOPLAZA"), TEXT("03   CARRERA") };
		for (int32 t = 0; t < 3; ++t)
		{
			UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			UTextBlock* T = Texto(WidgetTree, FText::FromString(Nombres[t]), 17, Gris);
			Apilar(V, T, 6.f, HAlign_Center);
			UBorder* Linea = Caja(WidgetTree, RojoCarrera, 2.f, FMargin(0.f));
			Apilar(V, Tamano(WidgetTree, Linea, 180.f, 4.f), 0.f, HAlign_Center);
			Poner(Tabs, V, 18.f);
			Pestanas.Add(Linea);
			TxtPestanas.Add(T);
		}
		Colocar(Lienzo, Tabs, FAnchors(0.5f, 0.f), FVector2D(0.5f, 0.f), FMargin(0.f, 46.f, 0.f, 0.f), true);
		TabsCabecera = Tabs;

		UButton* BGraf = BotonParrilla(WidgetTree, FText::FromString(TEXT("AJUSTES")), 14);
		BGraf->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::IrAGraficos);
		USizeBox* CajaAj = Tamano(WidgetTree, BGraf, 140.f, 36.f);
		Colocar(Lienzo, CajaAj, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FMargin(-48.f, 44.f, 0.f, 0.f), true);
		Cabecera = CajaAj;
	}

	// ================================================================ PAGINA 01: JUGADORES
	UCanvasPanel* PJug = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Colocar(Lienzo, PJug, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FMargin(0.f), false);
	PanelJugadores = PJug;
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Apilar(V, Texto(WidgetTree, FText::FromString(TEXT("¿CUÁNTOS JUGADORES?")), 15, RojoCarrera), 16.f, HAlign_Center);
		UHorizontalBox* Opciones = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		const TCHAR* Titulos[2] = { TEXT("1 JUGADOR"), TEXT("2 JUGADORES") };
		const TCHAR* Subs[2] = { TEXT("Pantalla completa  ·  carrera o campeonato"), TEXT("Pantalla dividida  ·  cada uno elige su monoplaza") };
		const TCHAR* Iconos[2] = { TEXT("1P"), TEXT("2P") };
		for (int32 m = 0; m < 2; ++m)
		{
			UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			FButtonStyle Estilo;
			Estilo.SetNormal(FSlateNoResource());
			Estilo.SetHovered(FSlateNoResource());
			Estilo.SetPressed(FSlateNoResource());
			Estilo.SetNormalPadding(FMargin(0.f));
			Estilo.SetPressedPadding(FMargin(0.f));
			B->SetStyle(Estilo);
			if (m == 0) { B->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::ElegirUnJugador); }
			else { B->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::ElegirDosJugadores); }
			UBorder* Marco = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.08f), 16.f, FMargin(3.f));
			UBorder* Fondo = Caja(WidgetTree, FLinearColor(0.025f, 0.03f, 0.045f, 0.92f), 14.f, FMargin(28.f, 24.f));
			Marco->SetContent(Fondo);
			UVerticalBox* VC = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Fondo->SetContent(VC);
			UTextBlock* Icono = Texto(WidgetTree, FText::FromString(Iconos[m]), 64, m == 0 ? RojoCarrera : Cian);
			Inclinar(Icono);
			Apilar(VC, Icono, 6.f, HAlign_Center);
			UTextBlock* T = Texto(WidgetTree, FText::FromString(Titulos[m]), 30);
			Apilar(VC, T, 6.f, HAlign_Center);
			Apilar(VC, Texto(WidgetTree, FText::FromString(Subs[m]), 14, Gris), 0.f, HAlign_Center);
			B->AddChild(Tamano(WidgetTree, Marco, 400.f, 230.f));
			Poner(Opciones, B, m == 0 ? 40.f : 0.f);
			MarcosModo.Add(Marco);
			TitulosModo.Add(T);
		}
		Apilar(V, Opciones, 18.f, HAlign_Center);
		Apilar(V, Texto(WidgetTree, FText::FromString(TEXT("Con 2 jugadores, el jugador 1 elige después el circuito, las vueltas y el clima.")), 14, Gris), 0.f, HAlign_Center);
		Colocar(PJug, V, FAnchors(0.5f, 0.5f), FVector2D(0.5f, 0.5f), FMargin(0.f, 10.f, 0.f, 0.f), true);
	}

	// ================================================================ PAGINA 02: MONOPLAZA
	UCanvasPanel* Garaje = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Colocar(Lienzo, Garaje, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FMargin(0.f), false);
	PanelGaraje = Garaje;
	{
		// ficha del equipo
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtEtiquetaJ1 = Texto(WidgetTree, FText::FromString(TEXT("JUGADOR 1   ·   A / D  o  MANDO 1")), 14, RojoCarrera);
		Apilar(V, TxtEtiquetaJ1, 4.f);
		TxtNumeroCoche = Texto(WidgetTree, FText::GetEmpty(), 14, Gris);
		Apilar(V, TxtNumeroCoche, 6.f);
		UHorizontalBox* Nombre = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FranjaEquipo = Caja(WidgetTree, RojoCarrera, 3.f, FMargin(0.f));
		UHorizontalBoxSlot* SF = Nombre->AddChildToHorizontalBox(Tamano(WidgetTree, FranjaEquipo, 8.f));
		SF->SetVerticalAlignment(VAlign_Fill);
		SF->SetPadding(FMargin(0.f, 6.f, 16.f, 6.f));
		UVerticalBox* VN = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtNombreCoche = Texto(WidgetTree, FText::GetEmpty(), 50);
		TxtNombreCoche->SetShadowOffset(FVector2D(3.f, 3.f));
		TxtSubCoche = Texto(WidgetTree, FText::GetEmpty(), 22, Gris);
		Apilar(VN, TxtNombreCoche, 0.f);
		Apilar(VN, TxtSubCoche, 0.f);
		{
			UHorizontalBoxSlot* SE = Nombre->AddChildToHorizontalBox(Escuderias::Crear(WidgetTree, Escuderias::De(TEXT("")), 104.f, 74.f, 26, &EmblemaGaraje));
			SE->SetVerticalAlignment(VAlign_Center);
			SE->SetPadding(FMargin(0.f, 0.f, 18.f, 0.f));
		}
		Nombre->AddChildToHorizontalBox(VN);
		Apilar(V, Nombre, 22.f);

		UBorder* Stats = Caja(WidgetTree, FLinearColor(0.02f, 0.025f, 0.035f, 0.8f), 12.f, FMargin(20.f, 16.f));
		UVerticalBox* VS = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Stats->SetContent(VS);
		Apilar(VS, Texto(WidgetTree, FText::FromString(TEXT("RENDIMIENTO")), 13, RojoCarrera), 10.f);
		const TCHAR* NombresStat[4] = { TEXT("VELOCIDAD"), TEXT("ACELERACIÓN"), TEXT("MANEJO"), TEXT("POTENCIA") };
		for (int32 s = 0; s < 4; ++s)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Poner(H, Tamano(WidgetTree, Texto(WidgetTree, FText::FromString(NombresStat[s]), 13, Gris), 120.f));
			for (int32 k = 0; k < NumSegmentos; ++k)
			{
				UBorder* Seg = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.1f), 2.f, FMargin(0.f));
				Poner(H, Tamano(WidgetTree, Seg, 13.f, 12.f), 3.f);
				Segmentos.Add(Seg);
			}
			UTextBlock* Num = Texto(WidgetTree, FText::GetEmpty(), 17);
			Poner(H, Tamano(WidgetTree, Num, 48.f))->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			TxtStats.Add(Num);
			Apilar(VS, H, s < 3 ? 8.f : 0.f);
		}
		Apilar(V, Stats, 0.f, HAlign_Left);
		Colocar(Garaje, V, FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(56.f, -60.f, 0.f, 0.f), true);
		FichaCoche = V;

		// tarjetas de equipo
		UHorizontalBox* Tira = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UButton* BAnt = BotonFlecha(WidgetTree, TEXT("<"));
		BAnt->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicAnterior);
		Poner(Tira, BAnt, 14.f);
		const int32 NumCoches = GI ? GI->Coches.Num() : 0;
		for (int32 c = 0; c < NumCoches; ++c)
		{
			FString Equipo, Modelo;
			FLinearColor Color;
			DatosEquipo(GI->Coches[c].Nombre, Equipo, Modelo, Color);
			FTarjeta T;
			T.Boton = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			FButtonStyle Estilo;
			Estilo.SetNormal(FSlateNoResource());
			Estilo.SetHovered(FSlateNoResource());
			Estilo.SetPressed(FSlateNoResource());
			Estilo.SetNormalPadding(FMargin(0.f));
			Estilo.SetPressedPadding(FMargin(0.f));
			T.Boton->SetStyle(Estilo);
			T.Boton->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicTarjeta);
			// marco (brilla con el color del equipo al elegirla) > fondo > [franja de color, textos]
			T.Marco = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.06f), 12.f, FMargin(2.f));
			T.Fondo = Caja(WidgetTree, FLinearColor(0.025f, 0.03f, 0.04f, 0.92f), 11.f, FMargin(0.f));
			T.Marco->SetContent(T.Fondo);
			UVerticalBox* VC = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			T.Fondo->SetContent(VC);
			T.Franja = Caja(WidgetTree, Color, 3.f, FMargin(0.f));
			UVerticalBoxSlot* SFr = VC->AddChildToVerticalBox(Tamano(WidgetTree, T.Franja, 0.f, 6.f));
			SFr->SetPadding(FMargin(14.f, 10.f, 14.f, 8.f));
			UHorizontalBox* Arriba = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			{
				UHorizontalBoxSlot* SEm = Poner(Arriba, Escuderias::Crear(WidgetTree, Escuderias::De(GI->Coches[c].Nombre.ToString()), 38.f, 22.f, 9, &T.Emblema));
				SEm->SetVerticalAlignment(VAlign_Center);
				SEm->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			}
			T.Equipo = Texto(WidgetTree, FText::FromString(Equipo), Equipo.Len() > 9 ? 12 : 14);
			UHorizontalBoxSlot* SEq = Poner(Arriba, T.Equipo);
			SEq->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			T.Jugador = Texto(WidgetTree, FText::GetEmpty(), 11, RojoCarrera);
			Poner(Arriba, T.Jugador)->SetVerticalAlignment(VAlign_Top);

			UVerticalBoxSlot* SAr = VC->AddChildToVerticalBox(Arriba);
			SAr->SetPadding(FMargin(14.f, 0.f, 14.f, 0.f));
			T.Modelo = Texto(WidgetTree, FText::FromString(Modelo), 13, Gris, false);
			UVerticalBoxSlot* SMo = VC->AddChildToVerticalBox(T.Modelo);
			SMo->SetPadding(FMargin(14.f, 2.f, 14.f, 14.f));
			// todas las tarjetas caben a lo ancho aunque haya muchos equipos
			T.Boton->AddChild(Tamano(WidgetTree, T.Marco, NumCoches > 7 ? 146.f : 186.f, 98.f));
			T.Marco->SetRenderTransformPivot(FVector2D(0.5f, 1.f));
			Poner(Tira, T.Boton, NumCoches > 7 ? 8.f : 12.f);
			WidgetsTarjetas.Add(T.Boton);
			Tarjetas.Add(T);
		}
		UButton* BSig = BotonFlecha(WidgetTree, TEXT(">"));
		BSig->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicSiguiente);
		Poner(Tira, BSig, 0.f);
		Colocar(Garaje, Tira, FAnchors(0.5f, 1.f), FVector2D(0.5f, 1.f), FMargin(0.f, -96.f, 0.f, 0.f), true);
		TiraTarjetas = Tira;

		// ficha del jugador 2 (solo con pantalla dividida)
		{
			const FLinearColor NaranjaJ2(1.f, 0.6f, 0.1f);
			UBorder* Caja2 = Caja(WidgetTree, FLinearColor(0.02f, 0.025f, 0.035f, 0.86f), 14.f, FMargin(22.f, 18.f));
			UVerticalBox* V2 = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			Caja2->SetContent(V2);
			Apilar(V2, Texto(WidgetTree, FText::FromString(TEXT("JUGADOR 2   ·   ← / →  o  MANDO 2")), 14, NaranjaJ2), 12.f);
			UHorizontalBox* N2 = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			FranjaJ2 = Caja(WidgetTree, NaranjaJ2, 3.f, FMargin(0.f));
			UHorizontalBoxSlot* SF2 = N2->AddChildToHorizontalBox(Tamano(WidgetTree, FranjaJ2, 6.f));
			SF2->SetVerticalAlignment(VAlign_Fill);
			SF2->SetPadding(FMargin(0.f, 4.f, 12.f, 4.f));
			UHorizontalBoxSlot* SE2 = N2->AddChildToHorizontalBox(Escuderias::Crear(WidgetTree, Escuderias::De(TEXT("")), 70.f, 50.f, 18, &EmblemaJ2));
			SE2->SetVerticalAlignment(VAlign_Center);
			SE2->SetPadding(FMargin(0.f, 0.f, 14.f, 0.f));
			UVerticalBox* VN2 = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
			TxtNombreJ2 = Texto(WidgetTree, FText::GetEmpty(), 30);
			TxtSubJ2 = Texto(WidgetTree, FText::GetEmpty(), 16, Gris);
			Apilar(VN2, TxtNombreJ2, 0.f);
			Apilar(VN2, TxtSubJ2, 0.f);
			N2->AddChildToHorizontalBox(VN2);
			Apilar(V2, N2, 14.f);
			const TCHAR* NombresStat2[4] = { TEXT("VELOCIDAD"), TEXT("ACELERACIÓN"), TEXT("MANEJO"), TEXT("POTENCIA") };
			for (int32 s = 0; s < 4; ++s)
			{
				UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				Poner(H, Tamano(WidgetTree, Texto(WidgetTree, FText::FromString(NombresStat2[s]), 12, Gris), 104.f));
				for (int32 k = 0; k < NumSegmentos; ++k)
				{
					UBorder* Seg = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.1f), 2.f, FMargin(0.f));
					Poner(H, Tamano(WidgetTree, Seg, 9.f, 9.f), 2.f);
					SegmentosJ2.Add(Seg);
				}
				Apilar(V2, H, s < 3 ? 6.f : 0.f);
			}
			Colocar(Garaje, Caja2, FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FMargin(-56.f, -90.f, 0.f, 0.f), true);
			FichaJ2 = Caja2;
		}

		// continuar
		UTextBlock* TxtCont = nullptr;
		UButton* BCont = BotonParrilla(WidgetTree, FText::FromString(TEXT("CONTINUAR   ›")), 24, true, &TxtCont);
		BCont->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::IrACarrera);
		Colocar(Garaje, Tamano(WidgetTree, BCont, 280.f, 58.f), FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FMargin(-56.f, -200.f, 0.f, 0.f), true);
	}

	// ================================================================ PAGINA 03: CARRERA
	UCanvasPanel* Carrera = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Colocar(Lienzo, Carrera, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FMargin(0.f), false);
	PanelCarrera = Carrera;
	CrearFilas();
	{
		UVerticalBox* Lista = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Apilar(Lista, Texto(WidgetTree, FText::FromString(TEXT("AJUSTES DE CARRERA")), 15, RojoCarrera), 12.f);
		for (int32 i = 0; i < Filas.Num(); ++i)
		{
			Apilar(Lista, CrearFilaVisual(i), 8.f);
		}
		Colocar(Carrera, Lista, FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(56.f, 20.f, 0.f, 0.f), true);
		ListaAjustes = Lista;

		// resumen
		UBorder* Tarjeta = Caja(WidgetTree, FLinearColor(0.02f, 0.025f, 0.035f, 0.88f), 14.f, FMargin(24.f, 20.f));
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Tarjeta->SetContent(V);
		Apilar(V, Texto(WidgetTree, FText::FromString(TEXT("RESUMEN")), 13, RojoCarrera), 10.f);
		UHorizontalBox* Coche = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		FranjaResumen = Caja(WidgetTree, RojoCarrera, 2.f, FMargin(0.f));
		UHorizontalBoxSlot* SFr = Coche->AddChildToHorizontalBox(Tamano(WidgetTree, FranjaResumen, 6.f));
		SFr->SetVerticalAlignment(VAlign_Fill);
		SFr->SetPadding(FMargin(0.f, 2.f, 12.f, 2.f));
		{
			UHorizontalBoxSlot* SE = Poner(Coche, Escuderias::Crear(WidgetTree, Escuderias::De(TEXT("")), 50.f, 32.f, 12, &EmblemaResumen));
			SE->SetVerticalAlignment(VAlign_Center);
			SE->SetPadding(FMargin(0.f, 0.f, 12.f, 0.f));
		}
		TxtResumenCoche = Texto(WidgetTree, FText::GetEmpty(), 26);
		Poner(Coche, TxtResumenCoche);
		Apilar(V, Coche, 14.f);
		for (int32 k = 0; k < 6; ++k)
		{
			UTextBlock* T = Texto(WidgetTree, FText::GetEmpty(), 15, Blanco, false);
			T->SetAutoWrapText(true);
			Apilar(V, T, 6.f);
			TxtResumen.Add(T);
		}
		UTextBlock* TxtCorrer = nullptr;
		BotonCorrer = BotonParrilla(WidgetTree, FText::FromString(TEXT("¡A LA PISTA!")), 30, true, &TxtCorrer);
		BotonCorrer->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::Correr);
		UVerticalBoxSlot* SC = V->AddChildToVerticalBox(Tamano(WidgetTree, BotonCorrer, 0.f, 66.f));
		SC->SetPadding(FMargin(0.f, 16.f, 0.f, 10.f));
		UButton* BVolver = BotonParrilla(WidgetTree, FText::FromString(TEXT("‹  CAMBIAR MONOPLAZA")), 15);
		BVolver->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::IrAGaraje);
		Apilar(V, Tamano(WidgetTree, BVolver, 0.f, 40.f), 0.f);
		Colocar(Carrera, Tamano(WidgetTree, Tarjeta, 400.f), FAnchors(1.f, 0.5f), FVector2D(1.f, 0.5f), FMargin(-56.f, 20.f, 0.f, 0.f), true);
		Resumen = Tarjeta;
	}


	// ================================================================ PORTADA (INICIO)
	UCanvasPanel* Inicio = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	Colocar(Lienzo, Inicio, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FMargin(0.f), false);
	PanelInicio = Inicio;
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		const TCHAR* Titulos[5] = { TEXT("CARRERA RÁPIDA"), TEXT("CAMPEONATO"), TEXT("AJUSTES"), TEXT("CONTROLES"), TEXT("SALIR") };
		const TCHAR* Subs[5] = { TEXT("Uno o dos jugadores  ·  elige circuito, vueltas, hora y clima"),
			TEXT("3, 5 u 8 rondas con puntos, clasificación y tiempo variable"),
			TEXT("Gráficos, sonido y accesibilidad"),
			TEXT("Teclado y mando: qué hace cada botón"),
			TEXT("Cerrar el juego") };
		for (int32 k = 0; k < 5; ++k)
		{
			EstiloUI::FElementoMenu E = EstiloUI::ElementoMenu(WidgetTree, k + 1, Titulos[k], Subs[k], 520.f, 32);
			E.Boton->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicInicio);
			Apilar(V, E.Boton, k == 1 ? 26.f : 8.f, HAlign_Left);
			ElementosInicio.Add(E);
		}
		Colocar(Inicio, V, FAnchors(0.f, 0.5f), FVector2D(0.f, 0.5f), FMargin(56.f, 70.f, 0.f, 0.f), true);

		// marca grande de la portada
		UVerticalBox* M = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UHorizontalBox* Fila = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		for (int32 t = 0; t < 3; ++t)
		{
			UBorder* Tajo = Caja(WidgetTree, t == 0 ? RojoCarrera : FLinearColor(1.f, 1.f, 1.f, 0.85f - t * 0.3f), 2.f, FMargin(0.f));
			Inclinar(Tajo, -16.f);
			Poner(Fila, Tamano(WidgetTree, Tajo, 14.f, 88.f), 8.f);
		}
		UVerticalBox* VT = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		UTextBlock* Et = Texto(WidgetTree, FText::FromString(TEXT("CAMPEONATO DE MONOPLAZAS")), 16, RojoCarrera);
		Et->SetShadowColorAndOpacity(FLinearColor::Transparent);
		Apilar(VT, Et, 0.f);
		UTextBlock* Gran = Texto(WidgetTree, FText::FromString(TEXT("GRAN PREMIO")), 78);
		Gran->SetFont(FuenteCifras(78));
		Gran->SetShadowOffset(FVector2D(4.f, 4.f));
		Apilar(VT, Gran, 0.f);
		Poner(Fila, VT, 0.f)->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
		Apilar(M, Fila, 0.f);
		Colocar(Inicio, M, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FMargin(56.f, 60.f, 0.f, 0.f), true);
		MarcaInicio = M;
	}

	// --- Pie: teclas de cada pantalla y datos del circuito
	{
		UHorizontalBox* Pie = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto Ayudas = [this](const TArray<TPair<TArray<const TCHAR*>, const TCHAR*>>& Lista)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (const auto& Par : Lista)
			{
				for (const TCHAR* T : Par.Key)
				{
					Poner(H, TeclaCap(WidgetTree, T, 13), 4.f);
				}
				Poner(H, Texto(WidgetTree, FText::FromString(Par.Value), 14, Blanco), 26.f);
			}
			return H;
		};
		using FAyuda = TPair<TArray<const TCHAR*>, const TCHAR*>;
		UHorizontalBox* AJ = Ayudas({ FAyuda(TArray<const TCHAR*>{ TEXT("A"), TEXT("D") }, TEXT("1 O 2 JUGADORES")), FAyuda(TArray<const TCHAR*>{ TEXT("ENTER") }, TEXT("CONTINUAR")),
			FAyuda(TArray<const TCHAR*>{ TEXT("ESC") }, TEXT("INICIO")) });
		AyudaJugadores = AJ;
		Poner(Pie, AJ);
		UHorizontalBox* AG = Ayudas({ FAyuda(TArray<const TCHAR*>{ TEXT("A"), TEXT("D") }, TEXT("EQUIPO")), FAyuda(TArray<const TCHAR*>{ TEXT("ENTER") }, TEXT("CONTINUAR")), FAyuda(TArray<const TCHAR*>{ TEXT("ESC") }, TEXT("VOLVER")) });
		UHorizontalBox* AC = Ayudas({ FAyuda(TArray<const TCHAR*>{ TEXT("W"), TEXT("S") }, TEXT("ELEGIR")), FAyuda(TArray<const TCHAR*>{ TEXT("A"), TEXT("D") }, TEXT("CAMBIAR")),
			FAyuda(TArray<const TCHAR*>{ TEXT("ENTER") }, TEXT("¡A LA PISTA!")), FAyuda(TArray<const TCHAR*>{ TEXT("ESC") }, TEXT("VOLVER")) });
		UHorizontalBox* AIn = Ayudas({ FAyuda(TArray<const TCHAR*>{ TEXT("W"), TEXT("S") }, TEXT("ELEGIR")), FAyuda(TArray<const TCHAR*>{ TEXT("ENTER") }, TEXT("ACEPTAR")),
			FAyuda(TArray<const TCHAR*>{ TEXT("G") }, TEXT("AJUSTES")) });
		AyudaGaraje = AG;
		AyudaCarrera = AC;
		AyudaInicio = AIn;
		Poner(Pie, AG);
		Poner(Pie, AC);
		Poner(Pie, AIn);
		UHorizontalBoxSlot* SE = Pie->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass()));
		SE->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Colocar(Lienzo, Pie, FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(56.f, -22.f, 56.f, 30.f), false);
	}

	// pantalla de ajustes (encima de todo)
	AjustesMenu = CreateWidget<UAjustesWidget>(GetOwningPlayer(), UAjustesWidget::StaticClass());
	if (AjustesMenu)
	{
		Colocar(Lienzo, AjustesMenu, FAnchors(0.f, 0.f, 1.f, 1.f), FVector2D::ZeroVector, FMargin(0.f), false);
		AjustesMenu->SetVisibility(ESlateVisibility::Collapsed);
		AjustesMenu->AlCerrar.AddUObject(this, &UMenuPrincipalWidget::CerrarAjustes);
	}

	for (TActorIterator<AExhibidorCoche> It(GetWorld()); It; ++It)
	{
		Exhibidor = *It;
		break;
	}

	int32 PaginaInicial = PaginaInicio;
	FParse::Value(FCommandLine::Get(), TEXT("MenuPagina="), PaginaInicial);   // pruebas
	int32 JugPrueba = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("MenuJugadores="), JugPrueba)) FijarJugadores(JugPrueba);
	Refrescar(true);
	MostrarPagina(PaginaInicial);
	int32 AjustesPrueba = -1;   // pruebas: -MenuAjustes=3 abre los ajustes en accesibilidad
	if (FParse::Value(FCommandLine::Get(), TEXT("MenuAjustes="), AjustesPrueba) && AjustesPrueba >= 0) { AbrirAjustes(AjustesPrueba); }
}

// ------------------------------------------------------------------ Estado

void UMenuPrincipalWidget::MostrarPagina(int32 Nueva)
{
	Pagina = FMath::Clamp(Nueva, 0, PaginaInicio);
	{
		int32 Desde, Hasta;
		RangoFilas(Desde, Hasta);
		if (FilaActiva < Desde || FilaActiva >= Hasta) { FilaActiva = Desde; }
	}
	InicioPagina = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
	PanelJugadores->SetVisibility(Pagina == 0 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PanelGaraje->SetVisibility(Pagina == 1 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PanelCarrera->SetVisibility(Pagina == 2 ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	PanelInicio->SetVisibility(Pagina == PaginaInicio ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
	AyudaInicio->SetVisibility(Pagina == PaginaInicio ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Cabecera->SetVisibility(Pagina == PaginaInicio ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	MarcaCabecera->SetVisibility(Pagina == PaginaInicio ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	TabsCabecera->SetVisibility(Pagina == PaginaInicio ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	AyudaJugadores->SetVisibility(Pagina == 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	AyudaGaraje->SetVisibility(Pagina == 1 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	AyudaCarrera->SetVisibility(Pagina == 2 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	for (int32 t = 0; t < Pestanas.Num(); ++t)
	{
		Pestanas[t]->SetBrushColor(t == Pagina ? RojoCarrera : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		TxtPestanas[t]->SetColorAndOpacity(FSlateColor(t == Pagina ? Blanco : Gris));
	}
	Refrescar(false);
}

void UMenuPrincipalWidget::Refrescar(bool bCambioCoche)
{
	UCarreraGameInstance* GI = GetGI();
	if (!GI)
	{
		return;
	}
	if (GI->Hora == EHoraDelDia::CicloCompleto)
	{
		GI->Hora = EHoraDelDia::Mediodia;   // el dia siempre avanza: solo se elige la hora de salida
	}
	for (int32 i = 0; i < Filas.Num(); ++i)
	{
		ValoresFila[i]->SetText(Filas[i].Valor());
	}

	const FInfoCoche Coche = GI->GetCocheActual();
	FString Equipo, Modelo;
	FLinearColor ColorEquipo;
	DatosEquipo(Coche.Nombre, Equipo, Modelo, ColorEquipo);
	TxtNumeroCoche->SetText(FText::FromString(FString::Printf(TEXT("EQUIPO  %02d / %02d"), GI->CocheSeleccionado + 1, GI->Coches.Num())));
	TxtNombreCoche->SetText(FText::FromString(Equipo));
	TxtSubCoche->SetText(FText::FromString(Modelo));
	FranjaEquipo->SetBrushColor(ColorEquipo);
	FranjaResumen->SetBrushColor(ColorEquipo);
	Escuderias::Pintar(EmblemaGaraje, Escuderias::De(Coche.Nombre.ToString()));
	Escuderias::Pintar(EmblemaResumen, Escuderias::De(Coche.Nombre.ToString()));
	TxtResumenCoche->SetText(FText::FromString(Equipo + TEXT("  ") + Modelo));

	// jugadores: tarjetas de la pagina 01 y ficha del J2 en el garaje
	const bool bDos = GI->Jugadores > 1;
	for (int32 m = 0; m < MarcosModo.Num(); ++m)
	{
		const bool bSel = (m == 1) == bDos;
		const FLinearColor C = m == 0 ? RojoCarrera : Cian;
		MarcosModo[m]->SetBrushColor(bSel ? C : FLinearColor(1.f, 1.f, 1.f, 0.08f));
		TitulosModo[m]->SetColorAndOpacity(FSlateColor(bSel ? Blanco : Gris));
	}
	TxtEtiquetaJ1->SetVisibility(bDos ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	FichaJ2->SetVisibility(bDos ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	if (bDos && GI->Coches.IsValidIndex(GI->CocheJugador2))
	{
		const FInfoCoche& C2 = GI->Coches[GI->CocheJugador2];
		FString Eq2, Mo2;
		FLinearColor Col2;
		DatosEquipo(C2.Nombre, Eq2, Mo2, Col2);
		TxtNombreJ2->SetText(FText::FromString(Eq2));
		TxtSubJ2->SetText(FText::FromString(Mo2));
		FranjaJ2->SetBrushColor(Col2);
		Escuderias::Pintar(EmblemaJ2, Escuderias::De(C2.Nombre.ToString()));
		const float V2[4] = { C2.Velocidad, C2.Aceleracion, C2.Manejo, C2.MultiplicadorPotencia * 0.97f };
		for (int32 s = 0; s < 4; ++s)
		{
			const int32 Llenos = FMath::Clamp(FMath::RoundToInt((V2[s] - 0.8f) / 0.22f * NumSegmentos), 1, NumSegmentos);
			for (int32 k = 0; k < NumSegmentos; ++k)
			{
				SegmentosJ2[s * NumSegmentos + k]->SetBrushColor(k < Llenos ? FLinearColor(Col2.R * 0.8f + 0.15f, Col2.G * 0.8f + 0.15f, Col2.B * 0.8f + 0.15f, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.1f));
			}
		}
	}
	for (int32 c = 0; c < Tarjetas.Num(); ++c)
	{
		const bool b1 = c == GI->CocheSeleccionado;
		const bool b2 = bDos && c == GI->CocheJugador2;
		Tarjetas[c].Jugador->SetText(FText::FromString(b1 && b2 ? TEXT("J1 J2") : b1 && bDos ? TEXT("J1") : b2 ? TEXT("J2") : TEXT("")));
		Tarjetas[c].Jugador->SetColorAndOpacity(FSlateColor(b2 && !b1 ? Cian : RojoCarrera));
	}

	const float Valores[4] = { Coche.Velocidad, Coche.Aceleracion, Coche.Manejo, Coche.MultiplicadorPotencia * 0.97f };
	for (int32 s = 0; s < 4; ++s)
	{
		// el catalogo va de ~0,9 a 1,05: se reparte en los segmentos para que se noten las diferencias
		const int32 Llenos = FMath::Clamp(FMath::RoundToInt((Valores[s] - 0.8f) / 0.22f * NumSegmentos), 1, NumSegmentos);
		for (int32 k = 0; k < NumSegmentos; ++k)
		{
			const float T = static_cast<float>(k) / (NumSegmentos - 1);
			const FLinearColor Lleno = FMath::Lerp(ColorEquipo * 0.75f + FLinearColor(0.1f, 0.1f, 0.1f), FLinearColor(0.9f, 0.95f, 1.f), T * 0.45f);
			Segmentos[s * NumSegmentos + k]->SetBrushColor(k < Llenos ? FLinearColor(Lleno.R, Lleno.G, Lleno.B, 1.f) : FLinearColor(1.f, 1.f, 1.f, 0.1f));
		}
		TxtStats[s]->SetText(FText::AsNumber(FMath::RoundToInt(s < 3 ? Valores[s] * 100.f : Coche.MultiplicadorPotencia * 100.f)));
	}

	// resumen de la carrera
	static const FLinearColor ColoresDif[] = { FLinearColor(0.3f, 0.95f, 0.45f), FLinearColor(0.3f, 0.75f, 1.f), FLinearColor(1.f, 0.7f, 0.15f), FLinearColor(1.f, 0.2f, 0.25f) };
	const FInfoPista Pista = GI->GetPistaActual();
	const FString Lineas[6] = {
		FString::Printf(TEXT("CIRCUITO      %s"), *Pista.Nombre.ToString().ToUpper()),
		FString::Printf(TEXT("VUELTAS        %d"), GI->Vueltas),
		GI->bModoCampeonato ? FString::Printf(TEXT("MODO            CAMPEONATO · %d RONDAS"), GI->NumRondas)
			: FString::Printf(TEXT("SALIDA         %s%s"), *UCarreraGameInstance::NombreHora(GI->Hora).ToString().ToUpper(), GI->bLluvia ? TEXT(" · LLUVIA") : TEXT("")),
		GI->bModoCampeonato ? FString::Printf(TEXT("PARRILLA      %d PILOTOS%s"), 2 * GI->Coches.Num(), GI->bConClasificacion ? TEXT(" · CON CLASIF.") : TEXT(""))
			: GI->Bots > 0 ? FString::Printf(TEXT("RIVALES        %d"), GI->Bots) : FString(TEXT("RIVALES        CONTRARRELOJ")),
		GI->Bots > 0 || GI->bModoCampeonato ? FString::Printf(TEXT("DIFICULTAD   %s"), *UCarreraGameInstance::NombreDificultad(GI->DificultadIA).ToString()) : FString(TEXT("DIFICULTAD   —")),
		FString::Printf(TEXT("CAMBIO         %s"), GI->bCambioManual ? TEXT("MANUAL") : TEXT("AUTOMÁTICO")),
	};
	for (int32 k = 0; k < TxtResumen.Num(); ++k)
	{
		TxtResumen[k]->SetText(FText::FromString(Lineas[k]));
		TxtResumen[k]->SetColorAndOpacity(FSlateColor(k == 4 && GI->Bots > 0 ? ColoresDif[FMath::Clamp(GI->DificultadIA, 0, 3)] : Blanco));
	}

	PintarFilas();
	if (Exhibidor.IsValid())
	{
		Exhibidor->SetColorTema(ColorEquipo);
		if (bCambioCoche)
		{
			// con 2 jugadores el estudio enseña el ultimo coche que se cambio
			Exhibidor->MostrarCoche(bDos && bUltimoCambioJ2 && GI->Coches.IsValidIndex(GI->CocheJugador2) ? GI->Coches[GI->CocheJugador2] : Coche);
		}
	}
}

void UMenuPrincipalWidget::PintarFilas()
{
	for (int32 i = 0; i < Filas.Num(); ++i)
	{
		const bool bActiva = i == FilaActiva;
		const bool bDisponible = Filas[i].Disponible();
		FondosFila[i]->SetBrushColor(bActiva ? FLinearColor(0.93f, 0.94f, 0.97f, 0.97f) : FLinearColor(0.03f, 0.035f, 0.05f, 0.82f));
		AcentosFila[i]->SetBrushColor(bActiva ? RojoCarrera : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		EtiquetasFila[i]->SetColorAndOpacity(FSlateColor(bActiva ? FLinearColor(0.25f, 0.27f, 0.32f) : Gris));
		const FLinearColor ColValor = bActiva ? TextoOscuro : Blanco;
		ValoresFila[i]->SetColorAndOpacity(FSlateColor(bDisponible ? ColValor : FLinearColor(ColValor.R, ColValor.G, ColValor.B, 0.35f)));
		const ESlateVisibility Flechas = bActiva ? ESlateVisibility::Visible : ESlateVisibility::Hidden;
		BotonesMenos[i]->SetVisibility(Flechas);
		BotonesMas[i]->SetVisibility(Flechas);
	}
}

void UMenuPrincipalWidget::CambiarFila(int32 Indice, int32 Delta)
{
	if (Filas.IsValidIndex(Indice) && GetGI())
	{
		Filas[Indice].Cambiar(Delta);
	}
}

void UMenuPrincipalWidget::CambiarCocheJ2(int32 Delta)
{
	if (UCarreraGameInstance* GI = GetGI())
	{
		GI->CocheJugador2 = Ciclar(GI->CocheJugador2, Delta, GI->Coches.Num());
		bUltimoCambioJ2 = true;
		Refrescar(true);
	}
}

void UMenuPrincipalWidget::FijarJugadores(int32 N)
{
	if (UCarreraGameInstance* GI = GetGI())
	{
		GI->Jugadores = FMath::Clamp(N, 1, 2);
		if (GI->Jugadores > 1)
		{
			GI->bModoCampeonato = false;   // el campeonato es de un jugador
			if (GI->CocheJugador2 == GI->CocheSeleccionado && GI->Coches.Num() > 1)
			{
				GI->CocheJugador2 = (GI->CocheSeleccionado + 1) % GI->Coches.Num();
			}
		}
		GI->Bots = FMath::Min(GI->Bots, GI->GetMaxBots());
		Refrescar(false);
	}
}

void UMenuPrincipalWidget::ElegirUnJugador() { FijarJugadores(1); MostrarPagina(1); }
void UMenuPrincipalWidget::ElegirDosJugadores() { FijarJugadores(2); MostrarPagina(1); }

void UMenuPrincipalWidget::CambiarCoche(int32 Delta)
{
	bUltimoCambioJ2 = false;
	if (UCarreraGameInstance* GI = GetGI())
	{
		GI->CocheSeleccionado = Ciclar(GI->CocheSeleccionado, Delta, GI->Coches.Num());
		Refrescar(true);
	}
}

void UMenuPrincipalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const float Ahora = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;

	// Pruebas: -CapturaEn=5 guarda una captura del menu y -SalirTras=7 cierra el juego
	{
		static float Captura = -2.f;
		static float SalirEn = -1.f;
		if (Captura < -1.f)
		{
			Captura = -1.f;
			FParse::Value(FCommandLine::Get(), TEXT("CapturaEn="), Captura);
			FParse::Value(FCommandLine::Get(), TEXT("SalirTras="), SalirEn);
		}
		if (Captura > 0.f && Ahora >= Captura)
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("menu_%.0f.png"), Captura), true, false);
			Captura = 0.f;
		}
		if (SalirEn > 0.f && Ahora >= SalirEn)
		{
			UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
			SalirEn = 0.f;
		}
		// -MenuCorrer=3: pulsa "A LA PISTA" sola a los 3 s (pruebas del juego empaquetado)
		static float CorrerEn = -2.f;
		if (CorrerEn < -1.f)
		{
			CorrerEn = -1.f;
			FParse::Value(FCommandLine::Get(), TEXT("MenuCorrer="), CorrerEn);
		}
		if (CorrerEn > 0.f && Ahora >= CorrerEn)
		{
			CorrerEn = 0.f;
			Correr();
			return;
		}
	}

	// el mando 2 (usuario 1 de Slate) tambien manda sus botones a este menu (ya construido: primer fotograma)
	if (!bFocoJ2 && FSlateApplication::IsInitialized() && GetCachedWidget().IsValid())
	{
		bFocoJ2 = true;
		FSlateApplication::Get().SetUserFocus(1, GetCachedWidget());
	}

	// entrada de la pagina: los paneles se deslizan desde los lados
	{
		const float E = 1.f - FMath::Pow(1.f - FMath::Clamp((Ahora - InicioPagina) / 0.35f, 0.f, 1.f), 3.f);
		if (Pagina == 0)
		{
			PanelJugadores->SetRenderOpacity(E);
		}
		else if (Pagina == 1)
		{
			FichaCoche->SetRenderTranslation(FVector2D((1.f - E) * -120.f, 0.f));
			FichaCoche->SetRenderOpacity(E);
			TiraTarjetas->SetRenderTranslation(FVector2D(0.f, (1.f - E) * 80.f));
			TiraTarjetas->SetRenderOpacity(E);
		}
		else if (Pagina == PaginaInicio)
		{
			const FVector2D Raton = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetCursorPos() : FVector2D::ZeroVector;
			const bool bRatonMovido = !Raton.Equals(Raton0, 1.f);
			Raton0 = Raton;
			for (int32 k = 0; k < ElementosInicio.Num(); ++k)
			{
				// las entradas llegan una detras de otra desde la izquierda
				const float Ek = 1.f - FMath::Pow(1.f - FMath::Clamp((Ahora - InicioPagina - 0.06f * k) / 0.35f, 0.f, 1.f), 3.f);
				ElementosInicio[k].Boton->SetRenderTranslation(FVector2D((1.f - Ek) * -160.f, 0.f));
				ElementosInicio[k].Boton->SetRenderOpacity(Ek);
				if (bRatonMovido && ElementosInicio[k].Boton->IsHovered()) { SelInicio = k; }
			}
			for (int32 k = 0; k < ElementosInicio.Num(); ++k)
			{
				EstiloUI::PintarElementoMenu(ElementosInicio[k], k == SelInicio, InDeltaTime);
			}
			MarcaInicio->SetRenderOpacity(E);
			MarcaInicio->SetRenderTranslation(FVector2D(0.f, (1.f - E) * -30.f));
		}
		else
		{
			ListaAjustes->SetRenderTranslation(FVector2D((1.f - E) * -120.f, 0.f));
			ListaAjustes->SetRenderOpacity(E);
			Resumen->SetRenderTranslation(FVector2D((1.f - E) * 120.f, 0.f));
			Resumen->SetRenderOpacity(E);
		}
	}

	// tarjetas: la elegida sube, crece y su marco brilla con el color del equipo
	if (const UCarreraGameInstance* GI = GetGI())
	{
		const float Dt = FMath::Min(InDeltaTime, 0.05f);
		for (int32 c = 0; c < Tarjetas.Num(); ++c)
		{
			FTarjeta& T = Tarjetas[c];
			const bool bSel = c == GI->CocheSeleccionado;
			const bool bEncima = T.Boton->IsHovered();
			T.Alzado = FMath::FInterpTo(T.Alzado, bSel ? 1.f : (bEncima ? 0.4f : 0.f), Dt, 12.f);
			FWidgetTransform TF;
			TF.Translation = FVector2D(0.f, -16.f * T.Alzado);
			TF.Scale = FVector2D(1.f + 0.06f * T.Alzado);
			T.Marco->SetRenderTransform(TF);
			FString E, M;
			FLinearColor C;
			DatosEquipo(GI->Coches[c].Nombre, E, M, C);
			const float Brillo = bSel ? 0.75f + 0.25f * FMath::Sin(Ahora * 4.f) : 0.f;
			T.Marco->SetBrushColor(bSel ? FLinearColor(C.R, C.G, C.B, Brillo) : FLinearColor(1.f, 1.f, 1.f, bEncima ? 0.25f : 0.06f));
			T.Fondo->SetBrushColor(bSel ? FLinearColor(0.05f, 0.06f, 0.08f, 0.96f) : FLinearColor(0.025f, 0.03f, 0.04f, 0.9f));
			T.Equipo->SetColorAndOpacity(FSlateColor(bSel ? Blanco : FLinearColor(0.8f, 0.82f, 0.86f)));
		}
	}

	// Con el raton: el ajuste bajo el cursor pasa a ser el activo (solo si el raton se ha movido)
	if (Pagina == 2 && FSlateApplication::IsInitialized())
	{
		const FVector2D Raton = FSlateApplication::Get().GetCursorPos();
		if (!Raton.Equals(UltimoRaton, 1.f))
		{
			UltimoRaton = Raton;
			for (int32 i = 0; i < FondosFila.Num(); ++i)
			{
				if (FondosFila[i]->IsHovered() && FilaActiva != i)
				{
					FilaActiva = i;
					PintarFilas();
					break;
				}
			}
		}
	}
}

// ------------------------------------------------------------------ Acciones

void UMenuPrincipalWidget::AlClicMenos()
{
	for (int32 i = 0; i < BotonesMenos.Num(); ++i)
	{
		if (BotonesMenos[i]->IsHovered())
		{
			FilaActiva = i;
			CambiarFila(i, -1);
			return;
		}
	}
}

void UMenuPrincipalWidget::AlClicMas()
{
	for (int32 i = 0; i < BotonesMas.Num(); ++i)
	{
		if (BotonesMas[i]->IsHovered())
		{
			FilaActiva = i;
			CambiarFila(i, 1);
			return;
		}
	}
}

void UMenuPrincipalWidget::AlClicTarjeta()
{
	UCarreraGameInstance* GI = GetGI();
	for (int32 c = 0; GI && c < Tarjetas.Num(); ++c)
	{
		if (Tarjetas[c].Boton->IsHovered())
		{
			if (GI->CocheSeleccionado == c)
			{
				IrACarrera();     // segundo clic en la elegida: continuar
			}
			else
			{
				GI->CocheSeleccionado = c;
				Refrescar(true);
			}
			return;
		}
	}
}

void UMenuPrincipalWidget::AlClicAnterior() { CambiarCoche(-1); }
void UMenuPrincipalWidget::AlClicSiguiente() { CambiarCoche(1); }
void UMenuPrincipalWidget::IrACarrera() { MostrarPagina(2); }
void UMenuPrincipalWidget::IrAGaraje() { MostrarPagina(1); }

void UMenuPrincipalWidget::Correr()
{
	if (UCarreraGameInstance* GI = GetGI())
	{
		if (GI->bModoCampeonato)
		{
			GI->EmpezarCampeonato();
		}
		else
		{
			GI->bCampeonatoActivo = false;
			GI->EmpezarCarrera();
		}
	}
}

void UMenuPrincipalWidget::Salir()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

FReply UMenuPrincipalWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	const bool bArriba = K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_LeftStick_Up;
	const bool bAbajo = K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down || K == EKeys::Gamepad_LeftStick_Down;
	const bool bIzq = K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_LeftStick_Left;
	const bool bDer = K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftStick_Right;
	const bool bAceptar = K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_Special_Right;
	const bool bVolver = K == EKeys::Escape || K == EKeys::BackSpace || K == EKeys::Gamepad_FaceButton_Right;

	if (AjustesMenu && AjustesMenu->GetVisibility() != ESlateVisibility::Collapsed)
	{
		AjustesMenu->ProcesarTecla(K);
		return FReply::Handled();
	}
	if (K == EKeys::G || K == EKeys::Gamepad_Special_Left)
	{
		IrAGraficos();
		return FReply::Handled();
	}
	if (Pagina == PaginaInicio)
	{
		if (bArriba || bAbajo) { SelInicio = Ciclar(SelInicio, bArriba ? -1 : 1, ElementosInicio.Num()); return FReply::Handled(); }
		if (bAceptar) { ActivarInicio(SelInicio); return FReply::Handled(); }
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (Pagina == 0)
	{
		if (bVolver) { MostrarPagina(PaginaInicio); return FReply::Handled(); }
		if (bIzq || bDer || bArriba || bAbajo) { FijarJugadores(GetGI() && GetGI()->Jugadores > 1 ? 1 : 2); return FReply::Handled(); }
		if (bAceptar) { MostrarPagina(1); return FReply::Handled(); }
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (Pagina == 1)
	{
		const bool bDos = GetGI() && GetGI()->Jugadores > 1;
		// con 2 jugadores: J2 = flechas del teclado o el segundo mando; J1 = A/D o el primer mando
		const bool bFlecha = K == EKeys::Left || K == EKeys::Right;
		const bool bDelJ2 = bDos && (bFlecha || (K.IsGamepadKey() && InKeyEvent.GetUserIndex() == 1));
		if (bIzq || bDer)
		{
			if (bDelJ2) { CambiarCocheJ2(bIzq ? -1 : 1); } else { CambiarCoche(bIzq ? -1 : 1); }
			return FReply::Handled();
		}
		if (bAceptar) { IrACarrera(); return FReply::Handled(); }
		if (bVolver) { MostrarPagina(0); return FReply::Handled(); }
		return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	}
	if (bArriba || bAbajo)
	{
		int32 Desde, Hasta;
		RangoFilas(Desde, Hasta);
		FilaActiva = Desde + Ciclar(FMath::Clamp(FilaActiva - Desde, 0, Hasta - Desde - 1), bArriba ? -1 : 1, Hasta - Desde);
		PintarFilas();
		return FReply::Handled();
	}
	if (bIzq || bDer) { CambiarFila(FilaActiva, bIzq ? -1 : 1); return FReply::Handled(); }
	if (bAceptar) { Correr(); return FReply::Handled(); }
	if (bVolver) { IrAGaraje(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
