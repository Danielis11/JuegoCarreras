#include "Menu/MenuPrincipalWidget.h"
#include "Menu/ExhibidorCoche.h"
#include "Core/CarreraGameInstance.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "UI/EstiloUI.h"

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
	const FLinearColor Cian(0.f, 0.78f, 1.f);
	const FLinearColor CianOscuro(0.f, 0.36f, 0.52f, 0.94f);
	const FLinearColor FondoFila(0.035f, 0.04f, 0.055f, 0.78f);
	const FLinearColor Tecla(0.86f, 0.89f, 0.93f);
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
		UBorder* B = Caja(Arbol, Tecla, 4.f, FMargin(7.f, 1.f));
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
		S.SetNormal(FSlateRoundedBoxBrush(FLinearColor(1.f, 1.f, 1.f, 0.08f), 4.f));
		S.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.78f, 1.f, 0.6f), 4.f));
		S.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.f, 0.5f, 0.7f, 0.8f), 4.f));
		S.SetNormalPadding(FMargin(12.f, 2.f));
		S.SetPressedPadding(FMargin(12.f, 3.f, 12.f, 1.f));
		B->SetStyle(S);
		UTextBlock* T = Texto(Arbol, FText::FromString(Simbolo), 20);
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

// ------------------------------------------------------------------ Opciones

void UMenuPrincipalWidget::CrearFilas()
{
	auto GI = [this]() { return GetGI(); };
	auto Siempre = []() { return true; };

	Filas.Add({ FText::FromString(TEXT("MONOPLAZA")),
		[this, GI](int32 D) { GI()->CocheSeleccionado = Ciclar(GI()->CocheSeleccionado, D, GI()->Coches.Num()); Refrescar(true); },
		[GI]() { return GI()->GetCocheActual().Nombre; }, Siempre });

	Filas.Add({ FText::FromString(TEXT("CIRCUITO")),
		[this, GI](int32 D) { GI()->PistaSeleccionada = Ciclar(GI()->PistaSeleccionada, D, GI()->Pistas.Num()); Refrescar(false); },
		[GI]() { return GI()->GetPistaActual().Nombre; }, Siempre });

	Filas.Add({ FText::FromString(TEXT("VUELTAS")),
		[this, GI](int32 D) { GI()->Vueltas = FMath::Clamp(GI()->Vueltas + D, 1, 10); Refrescar(false); },
		[GI]() { return FText::AsNumber(GI()->Vueltas); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("HORA DE SALIDA")),
		[this, GI](int32 D) { GI()->Hora = static_cast<EHoraDelDia>(Ciclar(static_cast<int32>(GI()->Hora), D, 4)); Refrescar(false); },
		[GI]() { return UCarreraGameInstance::NombreHora(GI()->Hora).ToUpper(); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("RIVALES IA")),
		[this, GI](int32 D) { GI()->Bots = FMath::Clamp(GI()->Bots + D, 0, UCarreraGameInstance::MaxBots); Refrescar(false); },
		[GI]() { return GI()->Bots > 0 ? FText::FromString(FString::Printf(TEXT("%d  ·  PARRILLA DE %d"), GI()->Bots, GI()->Bots + GI()->Jugadores))
			: FText::FromString(TEXT("NINGUNO")); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("CAJA DE CAMBIOS")),
		[this, GI](int32 D) { GI()->bCambioManual = !GI()->bCambioManual; Refrescar(false); },
		[GI]() { return FText::FromString(GI()->bCambioManual ? TEXT("MANUAL  (LEVAS)") : TEXT("AUTOMÁTICA")); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("CÁMARA")),
		[this, GI](int32 D) { GI()->CamaraInicial = Ciclar(GI()->CamaraInicial, D, ACarreraVehiculo::NumModosCamara); Refrescar(false); },
		[GI]() { return ACarreraVehiculo::NombreModoCamara(GI()->CamaraInicial); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("JUGADORES")),
		[this, GI](int32 D) { GI()->Jugadores = GI()->Jugadores > 1 ? 1 : 2; Refrescar(false); },
		[GI]() { return FText::FromString(GI()->Jugadores > 1 ? TEXT("2  ·  PANTALLA DIVIDIDA") : TEXT("1")); }, Siempre });

	Filas.Add({ FText::FromString(TEXT("MONOPLAZA J2")),
		[this, GI](int32 D) { GI()->Jugadores = 2; GI()->CocheJugador2 = Ciclar(GI()->CocheJugador2, D, GI()->Coches.Num()); Refrescar(false); },
		[GI]() { return GI()->Coches.IsValidIndex(GI()->CocheJugador2) ? GI()->Coches[GI()->CocheJugador2].Nombre : FText::FromString(TEXT("—")); },
		[GI]() { return GI()->Jugadores > 1; } });
}

UWidget* UMenuPrincipalWidget::CrearFilaVisual(int32 Indice)
{
	// Panel inclinado: [acento] ETIQUETA ............ <  VALOR  >
	UBorder* Fondo = Caja(WidgetTree, FondoFila, 3.f, FMargin(0.f, 0.f, 10.f, 0.f));
	Inclinar(Fondo);
	UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	Fondo->SetContent(H);

	UBorder* Acento = Caja(WidgetTree, Cian, 1.f, FMargin(0.f));
	UHorizontalBoxSlot* SA = H->AddChildToHorizontalBox(Tamano(WidgetTree, Acento, 7.f));
	SA->SetVerticalAlignment(VAlign_Fill);
	SA->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));

	UTextBlock* Etiqueta = Texto(WidgetTree, Filas[Indice].Etiqueta, 16, Gris);
	Poner(H, Tamano(WidgetTree, Etiqueta, 190.f), 4.f);

	UButton* Menos = BotonFlecha(WidgetTree, TEXT("<"));
	Menos->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::AlClicMenos);
	Poner(H, Menos);

	UTextBlock* Valor = Texto(WidgetTree, FText::GetEmpty(), 22);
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

	// --- Sombras: columna izquierda oscura (con borde suave) y franja inferior, para que el texto se lea sobre la escena
	{
		// muchas capas finas y poco opacas: el degradado no deja escalones visibles
		constexpr int32 NumCapas = 24;
		for (int32 i = 0; i < NumCapas; ++i)
		{
			const float Ancho = 1000.f - i * 14.f;
			UBorder* Sombra = Caja(WidgetTree, FLinearColor(0.f, 0.f, 0.01f, 0.045f), 0.f, FMargin(0.f));
			Sombra->SetVisibility(ESlateVisibility::HitTestInvisible);
			Colocar(Lienzo, Sombra, FAnchors(0.f, 0.f, 0.f, 1.f), FVector2D::ZeroVector, FMargin(0.f, 0.f, Ancho, 0.f), false);
		}
	}

	// --- Cabecera
	{
		UVerticalBox* Cab = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Apilar(Cab, Texto(WidgetTree, FText::FromString(TEXT("CAMPEONATO DE MONOPLAZAS")), 16, Cian), 0.f);
		UTextBlock* Titulo = Texto(WidgetTree, FText::FromString(TEXT("GRAN PREMIO")), 78);
		Titulo->SetShadowOffset(FVector2D(4.f, 4.f));
		Inclinar(Titulo);
		Apilar(Cab, Titulo, 4.f);
		UBorder* Banda = Caja(WidgetTree, Cian, 2.f, FMargin(18.f, 3.f, 26.f, 3.f));
		UTextBlock* TxtBanda = Texto(WidgetTree, FText::FromString(TEXT("CATALUNYA  ·  4,7 KM  ·  16 CURVAS")), 17, FLinearColor(0.01f, 0.03f, 0.05f));
		TxtBanda->SetShadowColorAndOpacity(FLinearColor::Transparent);
		Banda->SetContent(TxtBanda);
		Inclinar(Banda);
		Apilar(Cab, Banda, 0.f, HAlign_Left);
		Colocar(Lienzo, Cab, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FMargin(64.f, 44.f, 0.f, 0.f), true);
	}

	// --- Opciones
	CrearFilas();
	{
		UVerticalBox* Lista = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		for (int32 i = 0; i < Filas.Num(); ++i)
		{
			Apilar(Lista, CrearFilaVisual(i), 7.f);
		}

		// Accion principal y salir
		UTextBlock* TxtCorrer = nullptr;
		BotonCorrer = Boton(WidgetTree, FText::FromString(TEXT("¡A LA PISTA!")), 34, true, &TxtCorrer);
		BotonCorrer->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::Correr);
		Inclinar(BotonCorrer);
		Apilar(Lista, Tamano(WidgetTree, BotonCorrer, 640.f, 70.f), 10.f);
		UButton* BSalir = Boton(WidgetTree, FText::FromString(TEXT("SALIR DEL JUEGO")), 16);
		BSalir->OnClicked.AddDynamic(this, &UMenuPrincipalWidget::Salir);
		Inclinar(BSalir);
		Apilar(Lista, Tamano(WidgetTree, BSalir, 260.f, 40.f), 0.f, HAlign_Left);
		Colocar(Lienzo, Lista, FAnchors(0.f, 0.f), FVector2D::ZeroVector, FMargin(64.f, 236.f, 0.f, 0.f), true);
	}

	// --- Arriba a la derecha: controles de conduccion
	{
		UBorder* Tarjeta = Caja(WidgetTree, FLinearColor(0.02f, 0.025f, 0.035f, 0.8f), 6.f, FMargin(22.f, 16.f));
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Tarjeta->SetContent(V);
		Apilar(V, Texto(WidgetTree, FText::FromString(TEXT("CONDUCCIÓN")), 17, Cian), 8.f);
		struct FLinea { TArray<const TCHAR*> Teclas; const TCHAR* Accion; };
		const FLinea Lineas[] = {
			{ { TEXT("W"), TEXT("S") }, TEXT("acelerar  ·  frenar / marcha atrás") },
			{ { TEXT("A"), TEXT("D") }, TEXT("girar") },
			{ { TEXT("SHIFT"), TEXT("CTRL") }, TEXT("subir  ·  bajar marcha") },
			{ { TEXT("M") }, TEXT("cambio manual / automático") },
			{ { TEXT("C"), TEXT("X") }, TEXT("cámara siguiente  ·  anterior") },
			{ { TEXT("B") }, TEXT("mirar atrás (mantener)") },
			{ { TEXT("V") }, TEXT("retrovisor") },
			{ { TEXT("E") }, TEXT("DRS") },
			{ { TEXT("1"), TEXT("2"), TEXT("3") }, TEXT("neumático para boxes") },
			{ { TEXT("R") }, TEXT("volver a la pista") },
			{ { TEXT("ESC") }, TEXT("pausa") },
		};
		for (const FLinea& L : Lineas)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			UHorizontalBox* Caps = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			for (const TCHAR* T : L.Teclas)
			{
				Poner(Caps, TeclaCap(WidgetTree, T), 4.f);
			}
			Poner(H, Tamano(WidgetTree, Caps, 150.f));
			Poner(H, Texto(WidgetTree, FText::FromString(L.Accion), 14, Gris, false));
			Apilar(V, H, 4.f);
		}
		Apilar(V, Texto(WidgetTree, FText::FromString(TEXT("Mando:  RB / LB marchas  ·  B cámara  ·  X DRS")), 13, Gris, false), 0.f);
		Colocar(Lienzo, Tarjeta, FAnchors(1.f, 0.f), FVector2D(1.f, 0.f), FMargin(-48.f, 44.f, 0.f, 0.f), true);
	}

	// --- Abajo a la derecha: ficha del monoplaza
	{
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		TxtSubCoche = Texto(WidgetTree, FText::GetEmpty(), 15, Cian);
		Apilar(V, TxtSubCoche, 0.f, HAlign_Right);
		TxtNombreCoche = Texto(WidgetTree, FText::GetEmpty(), 58);
		TxtNombreCoche->SetShadowOffset(FVector2D(4.f, 4.f));
		Inclinar(TxtNombreCoche);
		Apilar(V, TxtNombreCoche, 8.f, HAlign_Right);

		UBorder* Stats = Caja(WidgetTree, FLinearColor(0.02f, 0.025f, 0.035f, 0.78f), 4.f, FMargin(18.f, 12.f));
		Inclinar(Stats);
		UVerticalBox* VS = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Stats->SetContent(VS);
		const TCHAR* Nombres[3] = { TEXT("VELOCIDAD"), TEXT("ACELERACIÓN"), TEXT("MANEJO") };
		for (int32 s = 0; s < 3; ++s)
		{
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Poner(H, Tamano(WidgetTree, Texto(WidgetTree, FText::FromString(Nombres[s]), 14, Gris), 140.f));
			for (int32 k = 0; k < NumSegmentos; ++k)
			{
				UBorder* Seg = Caja(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.1f), 1.f, FMargin(0.f));
				Poner(H, Tamano(WidgetTree, Seg, 16.f, 14.f), 3.f);
				Segmentos.Add(Seg);
			}
			UTextBlock* Num = Texto(WidgetTree, FText::GetEmpty(), 18);
			Poner(H, Tamano(WidgetTree, Num, 48.f))->SetPadding(FMargin(10.f, 0.f, 0.f, 0.f));
			TxtStats.Add(Num);
			Apilar(VS, H, s < 2 ? 6.f : 0.f);
		}
		Apilar(V, Stats, 0.f, HAlign_Right);
		Colocar(Lienzo, V, FAnchors(1.f, 1.f), FVector2D(1.f, 1.f), FMargin(-56.f, -84.f, 0.f, 0.f), true);
	}

	// --- Franja inferior: teclas del menu y datos del circuito
	{
		UBorder* Franja = Caja(WidgetTree, FLinearColor(0.f, 0.f, 0.01f, 0.82f), 0.f, FMargin(64.f, 0.f, 56.f, 0.f));
		UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		Franja->SetContent(H);
		Franja->SetVerticalAlignment(VAlign_Center);
		auto Ayuda = [this, H](std::initializer_list<const TCHAR*> Teclas, const TCHAR* Texto_)
		{
			for (const TCHAR* T : Teclas)
			{
				Poner(H, TeclaCap(WidgetTree, T, 14), 4.f);
			}
			Poner(H, Texto(WidgetTree, FText::FromString(Texto_), 15, Blanco), 30.f);
		};
		Ayuda({ TEXT("W"), TEXT("S") }, TEXT("ELEGIR"));
		Ayuda({ TEXT("A"), TEXT("D") }, TEXT("CAMBIAR"));
		Ayuda({ TEXT("ENTER") }, TEXT("¡A CORRER!"));
		UHorizontalBoxSlot* SE = H->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass()));
		SE->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		TxtPista = Texto(WidgetTree, FText::GetEmpty(), 14, Gris, false);
		TxtPista->SetJustification(ETextJustify::Right);
		Poner(H, TxtPista);
		Colocar(Lienzo, Franja, FAnchors(0.f, 1.f, 1.f, 1.f), FVector2D(0.f, 1.f), FMargin(0.f, 0.f, 0.f, 58.f), false);
	}

	for (TActorIterator<AExhibidorCoche> It(GetWorld()); It; ++It)
	{
		Exhibidor = *It;
		break;
	}

	Refrescar(true);
}

// ------------------------------------------------------------------ Estado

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
	TxtNombreCoche->SetText(FText::FromString(Coche.Nombre.ToString().Replace(TEXT("F1 "), TEXT("")).ToUpper()));
	TxtSubCoche->SetText(FText::FromString(FString::Printf(TEXT("MONOPLAZA F1  ·  %d / %d"), GI->CocheSeleccionado + 1, GI->Coches.Num())));
	const float Valores[3] = { Coche.Velocidad, Coche.Aceleracion, Coche.Manejo };
	for (int32 s = 0; s < 3; ++s)
	{
		// el catalogo va de ~0,9 a 1,05: se reparte en los segmentos para que se noten las diferencias
		const int32 Llenos = FMath::Clamp(FMath::RoundToInt((Valores[s] - 0.8f) / 0.22f * NumSegmentos), 1, NumSegmentos);
		for (int32 k = 0; k < NumSegmentos; ++k)
		{
			const float T = static_cast<float>(k) / (NumSegmentos - 1);
			const FLinearColor Lleno = FLinearColor::LerpUsingHSV(Cian, FLinearColor(0.2f, 1.f, 0.55f), T * 0.6f);
			Segmentos[s * NumSegmentos + k]->SetBrushColor(k < Llenos ? Lleno : FLinearColor(1.f, 1.f, 1.f, 0.1f));
		}
		TxtStats[s]->SetText(FText::AsNumber(FMath::RoundToInt(Valores[s] * 100.f)));
	}

	const FInfoPista Pista = GI->GetPistaActual();
	TxtPista->SetText(FText::Format(FText::FromString(TEXT("{0}   ·   {1}")), Pista.Nombre, Pista.Descripcion));

	PintarFilas();
	if (bCambioCoche && Exhibidor.IsValid())
	{
		Exhibidor->MostrarCoche(Coche);
	}
}

void UMenuPrincipalWidget::PintarFilas()
{
	for (int32 i = 0; i < Filas.Num(); ++i)
	{
		const bool bActiva = i == FilaActiva;
		const bool bDisponible = Filas[i].Disponible();
		FondosFila[i]->SetBrushColor(bActiva ? CianOscuro : FondoFila);
		AcentosFila[i]->SetBrushColor(bActiva ? Cian : FLinearColor(1.f, 1.f, 1.f, 0.12f));
		EtiquetasFila[i]->SetColorAndOpacity(FSlateColor(bActiva ? Blanco : Gris));
		ValoresFila[i]->SetColorAndOpacity(FSlateColor(bDisponible ? Blanco : FLinearColor(1.f, 1.f, 1.f, 0.35f)));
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

void UMenuPrincipalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Pruebas: -CapturaEn=5 guarda una captura del menu y -SalirTras=7 cierra el juego
	{
		static float Captura = -2.f;
		static float Salir = -1.f;
		if (Captura < -1.f)
		{
			Captura = -1.f;
			FParse::Value(FCommandLine::Get(), TEXT("CapturaEn="), Captura);
			FParse::Value(FCommandLine::Get(), TEXT("SalirTras="), Salir);
		}
		const float Ahora = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;
		if (Captura > 0.f && Ahora >= Captura)
		{
			FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("menu_%.0f.png"), Captura), true, false);
			Captura = 0.f;
		}
		if (Salir > 0.f && Ahora >= Salir)
		{
			UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
			Salir = 0.f;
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

	// Con el raton: la fila bajo el cursor pasa a ser la activa (solo si el raton se ha movido, para no pelear con el teclado)
	if (FSlateApplication::IsInitialized())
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

void UMenuPrincipalWidget::Correr()
{
	if (UCarreraGameInstance* GI = GetGI())
	{
		GI->EmpezarCarrera();
	}
}

void UMenuPrincipalWidget::Salir()
{
	UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false);
}

FReply UMenuPrincipalWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_LeftStick_Up)
	{
		FilaActiva = Ciclar(FilaActiva, -1, Filas.Num());
		PintarFilas();
		return FReply::Handled();
	}
	if (K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down || K == EKeys::Gamepad_LeftStick_Down)
	{
		FilaActiva = Ciclar(FilaActiva, 1, Filas.Num());
		PintarFilas();
		return FReply::Handled();
	}
	if (K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_LeftStick_Left)
	{
		CambiarFila(FilaActiva, -1);
		return FReply::Handled();
	}
	if (K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftStick_Right)
	{
		CambiarFila(FilaActiva, 1);
		return FReply::Handled();
	}
	if (K == EKeys::Enter || K == EKeys::SpaceBar || K == EKeys::Gamepad_FaceButton_Bottom || K == EKeys::Gamepad_Special_Right)
	{
		Correr();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
