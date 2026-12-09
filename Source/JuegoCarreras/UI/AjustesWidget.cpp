#include "UI/AjustesWidget.h"
#include "UI/EstiloUI.h"
#include "Core/AjustesGraficos.h"
#include "Core/AjustesJuego.h"
#include "Core/CarreraGameInstance.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Framework/Application/SlateApplication.h"

using namespace EstiloUI;

namespace
{
	const TCHAR* NombresCategoriaAjustes[4] = { TEXT("GRÁFICOS"), TEXT("SONIDO"), TEXT("CONTROLES"), TEXT("ACCESIBILIDAD") };

	UBorder* BloqueAjustes(UWidgetTree* Arbol, const FLinearColor& Color, float Radio, const FMargin& Relleno = FMargin(0.f))
	{
		UBorder* B = Arbol->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, Radio));
		B->SetBrushColor(Color);
		B->SetPadding(Relleno);
		return B;
	}

	USizeBox* MedidaAjustes(UWidgetTree* Arbol, UWidget* W, float Ancho, float Alto)
	{
		USizeBox* S = Arbol->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		if (Ancho > 0.f) { S->SetWidthOverride(Ancho); }
		if (Alto > 0.f) { S->SetHeightOverride(Alto); }
		S->SetContent(W);
		return S;
	}

	UTextBlock* EtqAjustes(UWidgetTree* Arbol, const FString& T, int32 Tam, const FLinearColor& C = Blanco, bool bCifras = false)
	{
		UTextBlock* X = Texto(Arbol, FText::FromString(T), Tam, C);
		if (bCifras) { X->SetFont(FuenteCifras(Tam)); }
		X->SetShadowColorAndOpacity(FLinearColor::Transparent);
		return X;
	}

	/** TeclaDibujada dibujada: placa clara con el nombre en oscuro. */
	UWidget* TeclaDibujada(UWidgetTree* Arbol, const FString& Nombre)
	{
		UBorder* B = BloqueAjustes(Arbol, FLinearColor(0.88f, 0.9f, 0.94f, 0.95f), 4.f, FMargin(7.f, 2.f));
		B->SetContent(EtqAjustes(Arbol, Nombre, 11, TextoOscuro));
		return B;
	}

	/** Boton del mando: circulo de color con su letra. */
	UWidget* BotonMandoDibujado(UWidgetTree* Arbol, const FString& Nombre, const FLinearColor& Color)
	{
		UBorder* B = BloqueAjustes(Arbol, Color, 10.f, FMargin(7.f, 2.f));
		B->SetContent(EtqAjustes(Arbol, Nombre, 11, Color.GetLuminance() > 0.45f ? TextoOscuro : Blanco));
		return B;
	}

	FButtonStyle EstiloInvisibleAjustes()
	{
		FButtonStyle S;
		S.SetNormal(FSlateNoResource());
		S.SetHovered(FSlateNoResource());
		S.SetPressed(FSlateNoResource());
		S.SetNormalPadding(FMargin(0.f));
		S.SetPressedPadding(FMargin(0.f));
		return S;
	}
}

void UAjustesWidget::CrearOpciones()
{
	using namespace AjustesGraficos;
	using AjustesJuego::EOpcion;
	auto Ciclar = [](int32 V, int32 D, int32 N) { return ((V + D) % N + N) % N; };
	auto Nivel = [Ciclar](int32 Actual, int32 D) { return Ciclar(FMath::Clamp(Actual, 0, 3), D, 4); };
	auto Sin = []() { return -1.f; };
	auto Add = [this](int32 Cat, const TCHAR* E, const TCHAR* D, TFunction<void(int32)> C, TFunction<FText()> V, TFunction<float()> B)
	{
		FOpcion O;
		O.Categoria = Cat;
		O.Etiqueta = FText::FromString(E);
		O.Descripcion = FText::FromString(D);
		O.Cambiar = MoveTemp(C);
		O.Valor = MoveTemp(V);
		O.Barra = MoveTemp(B);
		Opciones.Add(MoveTemp(O));
	};
	// opcion numerica de AjustesJuego con barra
	auto Numero = [&Add](int32 Cat, const TCHAR* E, const TCHAR* D, EOpcion Op, int32 Paso, const TCHAR* Formato)
	{
		const bool bPct = FString(Formato).Contains(TEXT("%%"));
		Add(Cat, E, D,
			[Op, Paso](int32 Dl) { AjustesJuego::Set(Op, AjustesJuego::Get(Op) + Dl * Paso); AjustesJuego::AplicarGlobales(nullptr); },
			[Op, bPct]() { return FText::FromString(FString::Printf(TEXT("%d%s"), AjustesJuego::Get(Op), bPct ? TEXT(" %") : TEXT(""))); },
			[Op]() { int32 Mi, Ma; AjustesJuego::Rango(Op, Mi, Ma); return float(AjustesJuego::Get(Op) - Mi) / float(FMath::Max(1, Ma - Mi)); });
	};
	auto SiNo = [&Add](int32 Cat, const TCHAR* E, const TCHAR* D, EOpcion Op, const TCHAR* Si, const TCHAR* No)
	{
		const FString S(Si), N(No);
		Add(Cat, E, D,
			[Op](int32) { AjustesJuego::Set(Op, AjustesJuego::Get(Op) ? 0 : 1); AjustesJuego::AplicarGlobales(nullptr); },
			[Op, S, N]() { return FText::FromString(AjustesJuego::Get(Op) ? S : N); }, []() { return -1.f; });
	};

	// ---------------- GRAFICOS
	Add(0, TEXT("CALIDAD GENERAL"), TEXT("Ajusta de una vez todas las opciones de abajo. BAJA para equipos modestos o portátiles con batería; ÉPICA para tarjetas potentes. Si cambias alguna opción suelta, aquí pondrá PERSONALIZADA."),
		[Nivel](int32 D) { SetCalidad(Nivel(GetCalidad() < 0 ? 2 : GetCalidad(), D)); }, []() { return NombreNivel(GetCalidad()); },
		[]() { return GetCalidad() < 0 ? -1.f : GetCalidad() / 3.f; });
	Add(0, TEXT("DETECTAR EQUIPO"), TEXT("Mide tu procesador y tu tarjeta gráfica (tarda un par de segundos) y elige la calidad que mejor va con ellos. Se hace sola la primera vez que abres el juego."),
		[](int32) { Detectar(); }, []() { return FText::FromString(TEXT("PULSA ‹ › PARA MEDIR")); }, Sin);
	Add(0, TEXT("RESOLUCIÓN INTERNA"), TEXT("Porcentaje de la resolución con la que se dibuja la imagen antes de escalarla a tu pantalla. Al 70-85 % se gana mucha fluidez perdiendo poca nitidez."),
		[](int32 D) { SetResolucion(GetResolucion() + D * 5); }, []() { return FText::FromString(FString::Printf(TEXT("%d %%"), GetResolucion())); },
		[]() { return (GetResolucion() - 50) / 50.f; });
	static const TCHAR* Grupos[NumGrupos] = { TEXT("SOMBRAS"), TEXT("ILUMINACIÓN"), TEXT("EFECTOS"), TEXT("TEXTURAS"), TEXT("DISTANCIA DE VISIÓN"), TEXT("VEGETACIÓN"), TEXT("ANTIALIASING") };
	static const TCHAR* Desc[NumGrupos] = {
		TEXT("Calidad y alcance de las sombras del sol y de los focos. Es de lo que más cuesta: bájala primero si el juego va a tirones."),
		TEXT("Luz rebotada y reflejos (en el asfalto mojado, la carrocería y los cristales). En BAJA se apaga la iluminación global: gana mucho rendimiento."),
		TEXT("Spray de la lluvia, humo, chispas y postproceso (brillos, profundidad de campo)."),
		TEXT("Resolución de las texturas. Solo depende de la memoria de la tarjeta gráfica: si tiene 4 GB o menos, usa MEDIA."),
		TEXT("A qué distancia se dibujan los objetos con todo detalle (gradas, árboles, coches lejanos)."),
		TEXT("Cantidad de hierba y plantas junto a la pista."),
		TEXT("Suaviza los bordes dentados de la imagen. En BAJA los bordes se ven más duros pero va más rápido."),
	};
	for (int32 g = 0; g < NumGrupos; ++g)
	{
		Add(0, Grupos[g], Desc[g], [g, Nivel](int32 D) { SetGrupo(g, Nivel(GetGrupo(g), D)); }, [g]() { return NombreNivel(GetGrupo(g)); },
			[g]() { return GetGrupo(g) / 3.f; });
	}
	Add(0, TEXT("LÍMITE DE FPS"), TEXT("Máximo de imágenes por segundo. Limitarlo a 60 deja el ritmo más estable, calienta menos el equipo y gasta menos batería."),
		[Ciclar](int32 D)
		{
			static const int32 Op[] = { 30, 60, 120, 144, 0 };
			int32 A = 4;
			for (int32 k = 0; k < 5; ++k) { if (GetLimiteFPS() == Op[k]) { A = k; } }
			SetLimiteFPS(Op[Ciclar(A, D, 5)]);
		},
		[]() { return GetLimiteFPS() > 0 ? FText::FromString(FString::Printf(TEXT("%d FPS"), GetLimiteFPS())) : FText::FromString(TEXT("SIN LÍMITE")); }, Sin);
	Add(0, TEXT("SINCRONIZACIÓN V."), TEXT("Espera a la pantalla para mostrar cada imagen: quita los cortes horizontales a cambio de un poco más de retraso en los controles."),
		[](int32) { SetVSync(!GetVSync()); }, []() { return FText::FromString(GetVSync() ? TEXT("SÍ") : TEXT("NO")); }, Sin);
	Add(0, TEXT("PANTALLA"), TEXT("Pantalla completa, ventana sin bordes (cambiar a otras aplicaciones es más rápido) o ventana normal."),
		[Ciclar](int32 D) { SetModoPantalla(Ciclar(GetModoPantalla(), D, 3)); },
		[]() { static const TCHAR* M[3] = { TEXT("COMPLETA"), TEXT("SIN BORDES"), TEXT("VENTANA") }; return FText::FromString(M[FMath::Clamp(GetModoPantalla(), 0, 2)]); }, Sin);
	Add(0, TEXT("CONTADOR DE FPS"), TEXT("Muestra abajo en el centro las imágenes por segundo durante la carrera, para ver el efecto de cada ajuste."),
		[](int32) { SetMostrarFPS(!GetMostrarFPS()); }, []() { return FText::FromString(GetMostrarFPS() ? TEXT("VISIBLE") : TEXT("OCULTO")); }, Sin);

	// ---------------- SONIDO
	Numero(1, TEXT("VOLUMEN GENERAL"), TEXT("Volumen de todo el juego."), EOpcion::VolumenGeneral, 1, TEXT("%d"));
	Numero(1, TEXT("MOTORES"), TEXT("Tu motor y el de los rivales."), EOpcion::VolumenMotor, 1, TEXT("%d"));
	Numero(1, TEXT("EFECTOS"), TEXT("Frenos, derrapes, pianos, cambios de marcha, lluvia, la salida y el público."), EOpcion::VolumenEfectos, 1, TEXT("%d"));
	Numero(1, TEXT("RADIO DEL EQUIPO"), TEXT("Los mensajes del ingeniero por radio (paradas, banderas, posiciones)."), EOpcion::VolumenRadio, 1, TEXT("%d"));

	// ---------------- CONTROLES
	Add(2, TEXT("CAJA DE CAMBIOS"), TEXT("AUTOMÁTICA: el coche cambia solo. MANUAL: subes y bajas con las levas (mayúsculas y control, o los botones superiores del mando). En carrera también se cambia con M o el botón de vista."),
		[this](int32) { if (UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>()) { GI->bCambioManual = !GI->bCambioManual; } },
		[this]() { const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>(); return FText::FromString(GI && GI->bCambioManual ? TEXT("MANUAL") : TEXT("AUTOMÁTICA")); }, Sin);
	Numero(2, TEXT("VIBRACIÓN DEL MANDO"), TEXT("Fuerza de la vibración al pisar pianos, derrapar o chocar. A 0 se apaga."), EOpcion::Vibracion, 1, TEXT("%d"));
	Numero(2, TEXT("SENSIBILIDAD DIRECCIÓN"), TEXT("Respuesta del stick del mando. Más baja: giros más suaves cerca del centro (más fácil en recta a alta velocidad). Más alta: el coche responde antes. Se aplica en la próxima carrera."),
		EOpcion::Sensibilidad, 1, TEXT("%d"));

	// ---------------- ACCESIBILIDAD
	Numero(3, TEXT("TAMAÑO DEL HUD"), TEXT("Agranda o reduce los paneles de la carrera (velocímetro, posiciones, mapa, neumáticos)."), EOpcion::EscalaHUD, 5, TEXT("%d %%"));
	Add(3, TEXT("DALTONISMO"), TEXT("Corrige los colores de toda la imagen para protanopia (rojo), deuteranopia (verde) o tritanopia (azul): banderas, neumáticos y sectores se distinguen mejor."),
		[Ciclar](int32 D) { AjustesJuego::Set(EOpcion::Daltonismo, Ciclar(AjustesJuego::Get(EOpcion::Daltonismo), D, 4)); AjustesJuego::AplicarGlobales(nullptr); },
		[]() { static const TCHAR* N[4] = { TEXT("NO"), TEXT("PROTANOPIA"), TEXT("DEUTERANOPIA"), TEXT("TRITANOPIA") }; return FText::FromString(N[FMath::Clamp(AjustesJuego::Get(EOpcion::Daltonismo), 0, 3)]); }, Sin);
	SiNo(3, TEXT("DESENFOQUE DE MOVIMIENTO"), TEXT("Emborrona lo que pasa rápido. Quítalo si te marea o si prefieres una imagen más nítida."), EOpcion::Desenfoque, TEXT("SÍ"), TEXT("NO"));
	SiNo(3, TEXT("MOVIMIENTO DE CÁMARA"), TEXT("La cámara abre el ángulo con la velocidad para dar sensación de rapidez. Apágalo si te mareas: la vista se queda fija."), EOpcion::MovimientoCamara, TEXT("SÍ"), TEXT("NO"));
	SiNo(3, TEXT("AYUDA A LA FRENADA"), TEXT("El coche frena solo lo justo antes de cada curva si vas demasiado rápido. Tú sigues acelerando y girando. Ideal para empezar o para jugar con una sola mano."),
		EOpcion::AyudaFrenada, TEXT("SÍ"), TEXT("NO"));
}

UWidget* UAjustesWidget::CrearFila(int32 Indice)
{
	FFilaVisual F;
	F.Fondo = BloqueAjustes(WidgetTree, PlacaMenu, 4.f, FMargin(0.f, 0.f, 8.f, 0.f));
	F.Fondo->SetVisibility(ESlateVisibility::Visible);
	UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	F.Fondo->SetContent(H);
	F.Marca = BloqueAjustes(WidgetTree, FLinearColor::Transparent, 1.f);
	UHorizontalBoxSlot* SM = H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, F.Marca, 5.f, 0.f));
	SM->SetVerticalAlignment(VAlign_Fill);
	F.Etiqueta = EtqAjustes(WidgetTree, Opciones[Indice].Etiqueta.ToString(), 15, GrisClaro);
	UHorizontalBoxSlot* SE = H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, F.Etiqueta, 260.f, 0.f));
	SE->SetVerticalAlignment(VAlign_Center);
	SE->SetPadding(FMargin(16.f, 0.f, 0.f, 0.f));
	auto Flecha = [this](const TCHAR* T)
	{
		UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
		B->SetStyle(EstiloInvisibleAjustes());
		B->AddChild(EtqAjustes(WidgetTree, T, 18, RojoCarrera, true));
		return B;
	};
	F.Menos = Flecha(TEXT("‹"));
	F.Menos->OnClicked.AddDynamic(this, &UAjustesWidget::AlClicMenos);
	H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, F.Menos, 28.f, 0.f))->SetVerticalAlignment(VAlign_Center);
	UVerticalBox* Centro = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	F.Valor = EtqAjustes(WidgetTree, TEXT(""), 16, Blanco, true);
	F.Valor->SetJustification(ETextJustify::Center);
	Centro->AddChildToVerticalBox(F.Valor)->SetHorizontalAlignment(HAlign_Center);
	UHorizontalBox* Seg = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	for (int32 k = 0; k < 10; ++k)
	{
		UBorder* S = BloqueAjustes(WidgetTree, FLinearColor(1.f, 1.f, 1.f, 0.1f), 1.f);
		UHorizontalBoxSlot* SS = Seg->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, S, 0.f, 4.f));
		SS->SetSize(ESlateSizeRule::Fill);
		SS->SetPadding(FMargin(k ? 2.f : 0.f, 0.f, 0.f, 0.f));
		F.Segmentos.Add(S);
	}
	UVerticalBoxSlot* SSeg = Centro->AddChildToVerticalBox(Seg);
	SSeg->SetPadding(FMargin(10.f, 3.f, 10.f, 0.f));
	UHorizontalBoxSlot* SC = H->AddChildToHorizontalBox(Centro);
	SC->SetSize(ESlateSizeRule::Fill);
	SC->SetVerticalAlignment(VAlign_Center);
	F.Mas = Flecha(TEXT("›"));
	F.Mas->OnClicked.AddDynamic(this, &UAjustesWidget::AlClicMas);
	H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, F.Mas, 28.f, 0.f))->SetVerticalAlignment(VAlign_Center);
	Retenidos.Add(F.Fondo);
	Filas.Add(F);
	return MedidaAjustes(WidgetTree, F.Fondo, 0.f, 44.f);
}

void UAjustesWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	CrearOpciones();

	UCanvasPanel* Lienzo = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Lienzo;
	// velo oscuro por todo
	UBorder* Velo = BloqueAjustes(WidgetTree, FLinearColor(0.f, 0.f, 0.005f, 0.72f), 0.f);
	UCanvasPanelSlot* SV = Lienzo->AddChildToCanvas(Velo);
	SV->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	SV->SetOffsets(FMargin(0.f));

	UBorder* Marco = BloqueAjustes(WidgetTree, FondoNegro, 6.f, FMargin(0.f));
	Marco->SetBrush(FSlateRoundedBoxBrush(FLinearColor::White, 6.f, FLinearColor(1.f, 1.f, 1.f, 0.08f), 1.f));
	Marco->SetBrushColor(FondoNegro);
	UVerticalBox* Todo = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Marco->SetContent(Todo);
	Panel = Marco;

	// cabecera: franja roja inclinada + titulo
	{
		UHorizontalBox* Cab = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UBorder* Franja = BloqueAjustes(WidgetTree, RojoCarrera, 2.f);
		Franja->SetRenderTransform(FWidgetTransform(FVector2D::ZeroVector, FVector2D(1.f, 1.f), FVector2D(-0.3f, 0.f), 0.f));
		UHorizontalBoxSlot* SF = Cab->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, Franja, 14.f, 40.f));
		SF->SetPadding(FMargin(0.f, 0.f, 16.f, 0.f));
		UVerticalBox* Tit = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Tit->AddChildToVerticalBox(EtqAjustes(WidgetTree, TEXT("GRAN PREMIO"), 12, RojoCarrera));
		Tit->AddChildToVerticalBox(EtqAjustes(WidgetTree, TEXT("AJUSTES"), 34, Blanco, true));
		Cab->AddChildToHorizontalBox(Tit)->SetVerticalAlignment(VAlign_Center);
		UVerticalBoxSlot* SC = Todo->AddChildToVerticalBox(Cab);
		SC->SetPadding(FMargin(30.f, 22.f, 30.f, 16.f));
	}

	UHorizontalBox* Cuerpo = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	UVerticalBoxSlot* SCu = Todo->AddChildToVerticalBox(Cuerpo);
	SCu->SetPadding(FMargin(30.f, 0.f, 30.f, 0.f));

	// columna 1: categorias
	{
		UVerticalBox* Cats = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		for (int32 c = 0; c < 4; ++c)
		{
			UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
			B->SetStyle(EstiloInvisibleAjustes());
			UBorder* F = BloqueAjustes(WidgetTree, PlacaMenu, 4.f, FMargin(14.f, 0.f));
			UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			H->AddChildToHorizontalBox(EtqAjustes(WidgetTree, FString::Printf(TEXT("0%d"), c + 1), 13, RojoCarrera, true))->SetVerticalAlignment(VAlign_Center);
			UTextBlock* T = EtqAjustes(WidgetTree, NombresCategoriaAjustes[c], 16, GrisClaro, true);
			UHorizontalBoxSlot* ST = H->AddChildToHorizontalBox(T);
			ST->SetPadding(FMargin(12.f, 0.f, 0.f, 0.f));
			ST->SetVerticalAlignment(VAlign_Center);
			F->SetContent(H);
			F->SetVerticalAlignment(VAlign_Center);
			B->AddChild(MedidaAjustes(WidgetTree, F, 220.f, 48.f));
			B->OnClicked.AddDynamic(this, &UAjustesWidget::AlClicCategoria);
			UVerticalBoxSlot* S = Cats->AddChildToVerticalBox(B);
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 6.f));
			BotonesCategoria.Add(B);
			FondosCategoria.Add(F);
			TxtCategoria.Add(T);
		}
		UHorizontalBoxSlot* S = Cuerpo->AddChildToHorizontalBox(Cats);
		S->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
	}
	// columna 2: opciones (todas creadas; se ven las de la categoria)
	{
		UVerticalBox* Lista = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		for (int32 i = 0; i < Opciones.Num(); ++i)
		{
			UVerticalBoxSlot* S = Lista->AddChildToVerticalBox(CrearFila(i));
			S->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
		}
		UHorizontalBoxSlot* S = Cuerpo->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, Lista, 560.f, 0.f));
		S->SetPadding(FMargin(0.f, 0.f, 20.f, 0.f));
	}
	// columna 3: explicacion de la opcion y, en controles, la tabla de teclas
	{
		UBorder* Info = BloqueAjustes(WidgetTree, PlacaMenu, 4.f, FMargin(20.f, 16.f));
		UVerticalBox* V = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		Info->SetContent(V);
		TxtTituloInfo = EtqAjustes(WidgetTree, TEXT(""), 18, Blanco, true);
		V->AddChildToVerticalBox(TxtTituloInfo);
		UBorder* Raya = BloqueAjustes(WidgetTree, RojoCarrera, 1.f);
		UVerticalBoxSlot* SR = V->AddChildToVerticalBox(MedidaAjustes(WidgetTree, Raya, 40.f, 3.f));
		SR->SetPadding(FMargin(0.f, 6.f, 0.f, 10.f));
		SR->SetHorizontalAlignment(HAlign_Left);
		TxtInfo = EtqAjustes(WidgetTree, TEXT(""), 14, GrisClaro);
		TxtInfo->SetAutoWrapText(true);
		V->AddChildToVerticalBox(TxtInfo);

		// tabla de controles
		UVerticalBox* Tabla = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
		{
			UHorizontalBox* Cab = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
			Cab->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, EtqAjustes(WidgetTree, TEXT("ACCIÓN"), 11, RojoCarrera), 132.f, 0.f));
			Cab->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, EtqAjustes(WidgetTree, TEXT("TECLADO"), 11, RojoCarrera), 124.f, 0.f));
			Cab->AddChildToHorizontalBox(EtqAjustes(WidgetTree, TEXT("MANDO"), 11, RojoCarrera));
			UVerticalBoxSlot* S = Tabla->AddChildToVerticalBox(Cab);
			S->SetPadding(FMargin(0.f, 14.f, 0.f, 6.f));
			const FLinearColor A(0.35f, 0.8f, 0.3f), B(0.9f, 0.25f, 0.2f), X(0.25f, 0.5f, 1.f), Y(1.f, 0.8f, 0.15f), G(0.75f, 0.78f, 0.84f);
			struct FFilaC { const TCHAR* Accion; TArray<FString> Teclas; FString Mando; FLinearColor Color; };
			const TArray<FFilaC> Lista = {
				{ TEXT("Acelerar"), { TEXT("W"), TEXT("↑") }, TEXT("RT"), G },
				{ TEXT("Frenar / atrás"), { TEXT("S"), TEXT("↓") }, TEXT("LT"), G },
				{ TEXT("Girar"), { TEXT("A"), TEXT("D") }, TEXT("STICK IZQ."), G },
				{ TEXT("Subir marcha"), { TEXT("MAYÚS") }, TEXT("RB"), G },
				{ TEXT("Bajar marcha"), { TEXT("CTRL") }, TEXT("LB"), G },
				{ TEXT("DRS"), { TEXT("E") }, TEXT("X"), X },
				{ TEXT("Freno de mano"), { TEXT("ESPACIO") }, TEXT("A"), A },
				{ TEXT("Cámara"), { TEXT("C") }, TEXT("B"), B },
				{ TEXT("Mirar atrás"), { TEXT("B") }, TEXT("L3"), G },
				{ TEXT("Retrovisor"), { TEXT("V") }, TEXT("R3"), G },
				{ TEXT("Volver a pista"), { TEXT("R") }, TEXT("Y"), Y },
				{ TEXT("Compuesto parada"), { TEXT("1"), TEXT("…"), TEXT("5") }, TEXT("CRUCETA"), G },
				{ TEXT("Tipo de cambio"), { TEXT("M") }, TEXT("VISTA"), G },
				{ TEXT("Pausa"), { TEXT("ESC") }, TEXT("MENÚ"), G },
			};
			for (const FFilaC& F : Lista)
			{
				UHorizontalBox* H = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, EtqAjustes(WidgetTree, F.Accion, 12, GrisClaro), 132.f, 0.f))->SetVerticalAlignment(VAlign_Center);
				UHorizontalBox* Ts = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
				for (const FString& T : F.Teclas)
				{
					Ts->AddChildToHorizontalBox(TeclaDibujada(WidgetTree, T))->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));
				}
				H->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, Ts, 124.f, 0.f))->SetVerticalAlignment(VAlign_Center);
				H->AddChildToHorizontalBox(BotonMandoDibujado(WidgetTree, F.Mando, F.Color))->SetVerticalAlignment(VAlign_Center);
				UVerticalBoxSlot* S2 = Tabla->AddChildToVerticalBox(H);
				S2->SetPadding(FMargin(0.f, 0.f, 0.f, 5.f));
			}
		}
		V->AddChildToVerticalBox(Tabla);
		TablaControles = Tabla;
		UHorizontalBoxSlot* S = Cuerpo->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, Info, 390.f, 0.f));
		S->SetVerticalAlignment(VAlign_Fill);
	}

	// pie: teclas y volver
	{
		UHorizontalBox* Pie = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		auto Ayuda = [this, Pie](const TArray<FString>& Ts, const TCHAR* Que)
		{
			for (const FString& T : Ts)
			{
				UHorizontalBoxSlot* ST = Pie->AddChildToHorizontalBox(TeclaDibujada(WidgetTree, T));
				ST->SetPadding(FMargin(0.f, 0.f, 3.f, 0.f));
				ST->SetVerticalAlignment(VAlign_Center);
			}
			UHorizontalBoxSlot* S = Pie->AddChildToHorizontalBox(EtqAjustes(WidgetTree, Que, 12, GrisClaro));
			S->SetPadding(FMargin(4.f, 0.f, 22.f, 0.f));
			S->SetVerticalAlignment(VAlign_Center);
		};
		Ayuda({ TEXT("W"), TEXT("S") }, TEXT("ELEGIR"));
		Ayuda({ TEXT("A"), TEXT("D") }, TEXT("CAMBIAR"));
		Ayuda({ TEXT("Q"), TEXT("E") }, TEXT("APARTADO  (LB / RB)"));
		Ayuda({ TEXT("ESC") }, TEXT("VOLVER"));
		UHorizontalBoxSlot* SE = Pie->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass()));
		SE->SetSize(ESlateSizeRule::Fill);
		UButton* BVolver = BotonParrilla(WidgetTree, FText::FromString(TEXT("VOLVER")), 16, true);
		BVolver->OnClicked.AddDynamic(this, &UAjustesWidget::AlClicVolver);
		Pie->AddChildToHorizontalBox(MedidaAjustes(WidgetTree, BVolver, 160.f, 40.f))->SetVerticalAlignment(VAlign_Center);
		UVerticalBoxSlot* SP = Todo->AddChildToVerticalBox(Pie);
		SP->SetPadding(FMargin(30.f, 18.f, 30.f, 22.f));
	}

	UCanvasPanelSlot* SP = Lienzo->AddChildToCanvas(Marco);
	SP->SetAnchors(FAnchors(0.5f, 0.5f));
	SP->SetAlignment(FVector2D(0.5f, 0.5f));
	SP->SetAutoSize(true);

	AjustesJuego::AplicarGlobales(this);
	ElegirCategoria(0);
}

void UAjustesWidget::Abrir(int32 NuevaCategoria)
{
	Aparicion = 0.f;
	ElegirCategoria(NuevaCategoria);
	SetKeyboardFocus();
}

void UAjustesWidget::ElegirCategoria(int32 Nueva)
{
	Categoria = (Nueva % 4 + 4) % 4;
	Activa = -1;
	for (int32 i = 0; i < Opciones.Num(); ++i)
	{
		const bool bVer = Opciones[i].Categoria == Categoria;
		Filas[i].Fondo->GetParent()->SetVisibility(bVer ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (bVer && Activa < 0) { Activa = i; }
	}
	TablaControles->SetVisibility(Categoria == 2 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	Refrescar();
}

void UAjustesWidget::Refrescar()
{
	for (int32 c = 0; c < FondosCategoria.Num(); ++c)
	{
		const bool bSel = c == Categoria;
		FondosCategoria[c]->SetBrushColor(bSel ? FLinearColor(0.93f, 0.94f, 0.97f) : PlacaMenu);
		TxtCategoria[c]->SetColorAndOpacity(FSlateColor(bSel ? TextoOscuro : GrisClaro));
	}
	for (int32 i = 0; i < Opciones.Num(); ++i)
	{
		FFilaVisual& F = Filas[i];
		const bool bAct = i == Activa;
		F.Fondo->SetBrushColor(bAct ? FLinearColor(0.93f, 0.94f, 0.97f) : PlacaMenu);
		F.Marca->SetBrushColor(bAct ? RojoCarrera : FLinearColor::Transparent);
		F.Etiqueta->SetColorAndOpacity(FSlateColor(bAct ? TextoOscuro : GrisClaro));
		F.Valor->SetColorAndOpacity(FSlateColor(bAct ? TextoOscuro : Blanco));
		F.Valor->SetText(Opciones[i].Valor());
		F.Menos->SetVisibility(bAct ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		F.Mas->SetVisibility(bAct ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		const float B = Opciones[i].Barra();
		for (int32 k = 0; k < F.Segmentos.Num(); ++k)
		{
			F.Segmentos[k]->SetVisibility(B < 0.f ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			const bool bLleno = B >= 0.f && (k + 0.5f) / F.Segmentos.Num() <= B + 0.001f;
			F.Segmentos[k]->SetBrushColor(bLleno ? RojoCarrera : (bAct ? FLinearColor(0.f, 0.f, 0.f, 0.15f) : FLinearColor(1.f, 1.f, 1.f, 0.1f)));
		}
	}
	if (Opciones.IsValidIndex(Activa))
	{
		TxtTituloInfo->SetText(Opciones[Activa].Etiqueta);
		TxtInfo->SetText(Opciones[Activa].Descripcion);
	}
}

void UAjustesWidget::Mover(int32 Delta)
{
	TArray<int32> Visibles;
	for (int32 i = 0; i < Opciones.Num(); ++i)
	{
		if (Opciones[i].Categoria == Categoria) { Visibles.Add(i); }
	}
	if (Visibles.Num() == 0) { return; }
	const int32 Pos = FMath::Max(0, Visibles.IndexOfByKey(Activa));
	Activa = Visibles[((Pos + Delta) % Visibles.Num() + Visibles.Num()) % Visibles.Num()];
	Refrescar();
}

void UAjustesWidget::Cambiar(int32 Delta)
{
	if (Opciones.IsValidIndex(Activa))
	{
		Opciones[Activa].Cambiar(Delta);
		Refrescar();   // la calidad general cambia varias filas a la vez
	}
}

bool UAjustesWidget::ProcesarTecla(const FKey& K)
{
	if (K == EKeys::Up || K == EKeys::W || K == EKeys::Gamepad_DPad_Up || K == EKeys::Gamepad_LeftStick_Up) { Mover(-1); return true; }
	if (K == EKeys::Down || K == EKeys::S || K == EKeys::Gamepad_DPad_Down || K == EKeys::Gamepad_LeftStick_Down) { Mover(1); return true; }
	if (K == EKeys::Left || K == EKeys::A || K == EKeys::Gamepad_DPad_Left || K == EKeys::Gamepad_LeftStick_Left) { Cambiar(-1); return true; }
	if (K == EKeys::Right || K == EKeys::D || K == EKeys::Gamepad_DPad_Right || K == EKeys::Gamepad_LeftStick_Right || K == EKeys::Enter
		|| K == EKeys::Gamepad_FaceButton_Bottom) { Cambiar(1); return true; }
	if (K == EKeys::Q || K == EKeys::Gamepad_LeftShoulder) { ElegirCategoria(Categoria - 1); return true; }
	if (K == EKeys::E || K == EKeys::Gamepad_RightShoulder || K == EKeys::Tab) { ElegirCategoria(Categoria + 1); return true; }
	if (K == EKeys::Escape || K == EKeys::BackSpace || K == EKeys::Gamepad_FaceButton_Right || K == EKeys::Gamepad_Special_Right)
	{
		AlClicVolver();
		return true;
	}
	return false;
}

FReply UAjustesWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	return ProcesarTecla(InKeyEvent.GetKey()) ? FReply::Handled() : Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAjustesWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	// entrada: el panel sube un poco y aparece
	Aparicion = FMath::Min(1.f, Aparicion + InDeltaTime / 0.25f);
	const float E = 1.f - FMath::Pow(1.f - Aparicion, 3.f);
	if (Panel)
	{
		Panel->SetRenderOpacity(E);
		Panel->SetRenderTranslation(FVector2D(0.f, (1.f - E) * 40.f));
	}
	// raton: la fila bajo el cursor pasa a ser la activa
	if (FSlateApplication::IsInitialized())
	{
		const FVector2D Raton = FSlateApplication::Get().GetCursorPos();
		if (!Raton.Equals(UltimoRaton, 1.f))
		{
			UltimoRaton = Raton;
			for (int32 i = 0; i < Filas.Num(); ++i)
			{
				if (Opciones[i].Categoria == Categoria && Filas[i].Fondo->IsHovered() && Activa != i)
				{
					Activa = i;
					Refrescar();
					break;
				}
			}
		}
	}
}

void UAjustesWidget::AlClicMenos()
{
	for (int32 i = 0; i < Filas.Num(); ++i)
	{
		if (Filas[i].Menos->IsHovered()) { Activa = i; Cambiar(-1); return; }
	}
}

void UAjustesWidget::AlClicMas()
{
	for (int32 i = 0; i < Filas.Num(); ++i)
	{
		if (Filas[i].Mas->IsHovered()) { Activa = i; Cambiar(1); return; }
	}
}

void UAjustesWidget::AlClicCategoria()
{
	for (int32 c = 0; c < BotonesCategoria.Num(); ++c)
	{
		if (BotonesCategoria[c]->IsHovered()) { ElegirCategoria(c); return; }
	}
}

void UAjustesWidget::AlClicVolver()
{
	AlCerrar.Broadcast();
}
