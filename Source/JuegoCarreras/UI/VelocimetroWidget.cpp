#include "UI/VelocimetroWidget.h"
#include "UI/EstiloUI.h"
#include "Vehiculos/CarreraVehiculo.h"
#include "Vehiculos/CocheF1.h"

#include "ChaosWheeledVehicleMovementComponent.h"
#include "Rendering/DrawElements.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"

namespace
{
	constexpr float VelocidadEsfera = 360.f;     // km/h al final de la esfera
	constexpr float AnguloInicio = 135.f;        // grados (pantalla, Y hacia abajo): abajo a la izquierda
	constexpr float Barrido = 270.f;             // hasta abajo a la derecha pasando por arriba
	const FLinearColor ColorAcento(0.15f, 0.85f, 0.95f);   // turquesa
	const FLinearColor ColorAguja(1.f, 0.35f, 0.05f);

	FVector2D Polar(const FVector2D& C, float Radio, float Grados)
	{
		const float R = FMath::DegreesToRadians(Grados);
		return C + FVector2D(FMath::Cos(R), FMath::Sin(R)) * Radio;
	}

	TArray<FVector2D> Arco(const FVector2D& C, float Radio, float Desde, float Hasta, int32 Segmentos)
	{
		TArray<FVector2D> P;
		Segmentos = FMath::Max(1, Segmentos);
		for (int32 i = 0; i <= Segmentos; ++i)
		{
			P.Add(Polar(C, Radio, FMath::Lerp(Desde, Hasta, (float)i / Segmentos)));
		}
		return P;
	}

	FLinearColor ColorDesgaste(float D)
	{
		return D < 0.45f ? FLinearColor(0.2f, 0.9f, 0.3f) : (D < 0.75f ? FLinearColor(1.f, 0.8f, 0.1f) : FLinearColor(1.f, 0.15f, 0.1f));
	}
}

UVelocimetroWidget::UVelocimetroWidget(const FObjectInitializer& Inicializador)
	: Super(Inicializador)
{
	Disco.DrawAs = ESlateBrushDrawType::RoundedBox;
	Disco.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Disco.TintColor = FSlateColor(FLinearColor::White);
	Caja.DrawAs = ESlateBrushDrawType::RoundedBox;
	Caja.OutlineSettings.RoundingType = ESlateBrushRoundingType::FixedRadius;
	Caja.OutlineSettings.CornerRadii = FVector4(4.f, 4.f, 4.f, 4.f);
	Caja.TintColor = FSlateColor(FLinearColor::White);
}

void UVelocimetroWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const ACarreraVehiculo* Coche = Cast<ACarreraVehiculo>(GetOwningPlayerPawn());
	if (!Coche)
	{
		return;
	}
	VelocidadMostrada = FMath::FInterpTo(VelocidadMostrada, Coche->GetVelocidadKmh(), InDeltaTime, 12.f);
	float Rpm = 0.f;
	if (const UChaosWheeledVehicleMovementComponent* Mov = Cast<UChaosWheeledVehicleMovementComponent>(Coche->GetVehicleMovementComponent()))
	{
		Rpm = Mov->GetEngineRotationSpeed() / FMath::Max(1.f, Mov->EngineSetup.MaxRPM);
	}
	RevolucionesMostradas = FMath::FInterpTo(RevolucionesMostradas, FMath::Clamp(Rpm, 0.f, 1.f), InDeltaTime, 15.f);
}

int32 UVelocimetroWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Culling,
	FSlateWindowElementList& Out, int32 Capa, const FWidgetStyle& Estilo, bool bPadreActivo) const
{
	Capa = Super::NativePaint(Args, Geo, Culling, Out, Capa, Estilo, bPadreActivo);
	const ACarreraVehiculo* Coche = Cast<ACarreraVehiculo>(GetOwningPlayerPawn());
	const FVector2D Tam = Geo.GetLocalSize();
	const float Lado = FMath::Min(Tam.X, Tam.Y);
	const FVector2D C = Tam * 0.5f;
	const float R = Lado * 0.5f - 4.f;
	const float Escala = Lado / 260.f;
	const FPaintGeometry Todo = Geo.ToPaintGeometry();
	const float Ahora = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.f;

	auto Caja2D = [&](const FVector2D& Centro, const FVector2D& Medida, const FSlateBrush* Pincel, const FLinearColor& Color, int32 L)
	{
		FSlateDrawElement::MakeBox(Out, L, Geo.ToPaintGeometry(FVector2f(Medida), FSlateLayoutTransform(FVector2f(Centro - Medida * 0.5f))),
			Pincel, ESlateDrawEffect::None, Color);
	};
	const TSharedRef<FSlateFontMeasure> Medir = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Texto = [&](const FString& S, const FVector2D& Centro, const FSlateFontInfo& F, const FLinearColor& Color, int32 L)
	{
		const FVector2D M = Medir->Measure(S, F);
		FSlateDrawElement::MakeText(Out, L, Geo.ToPaintGeometry(FVector2f(M), FSlateLayoutTransform(FVector2f(Centro - M * 0.5f))),
			S, F, ESlateDrawEffect::None, Color);
	};
	auto Tam_ = [&](int32 Puntos) { return FMath::Max(6, FMath::RoundToInt(Puntos * Escala)); };

	// Fondo: disco oscuro translucido con un filo claro y un segundo aro tenue por dentro
	Caja2D(C, FVector2D(2 * R, 2 * R), &Disco, FLinearColor(0.008f, 0.012f, 0.02f, 0.62f), Capa + 1);
	FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Arco(C, R - 1.f, 0.f, 360.f, 96), ESlateDrawEffect::None, FLinearColor(0.75f, 0.85f, 1.f, 0.22f), true, 1.5f);
	FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Arco(C, R * 0.56f, 0.f, 360.f, 72), ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.05f), true, 1.f);

	// Revoluciones: 34 segmentos tipo LED por arriba (verde, amarillo, rojo). El aviso de cambio ya lo da
	// la barra de luces de encima, asi que aqui no parpadea nada.
	const int32 Leds = 34;
	const float RadioLed = R - 15.f * Escala;
	for (int32 i = 0; i < Leds; ++i)
	{
		const float T0 = (float)i / Leds;
		const float A0 = AnguloInicio + Barrido * (T0 + 0.18f / Leds);
		const float A1 = AnguloInicio + Barrido * ((i + 1.f) / Leds - 0.18f / Leds);
		const bool bEncendido = T0 < RevolucionesMostradas;
		const FLinearColor Col = T0 < 0.62f ? FLinearColor(0.1f, 0.95f, 0.4f) : (T0 < 0.82f ? FLinearColor(1.f, 0.78f, 0.05f) : FLinearColor(1.f, 0.12f, 0.1f));
		FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Arco(C, RadioLed, A0, A1, 2), ESlateDrawEffect::None,
			bEncendido ? Col : FLinearColor(1.f, 1.f, 1.f, 0.07f), true, 11.f * Escala);
	}

	// Velocidad: arco fino por dentro de los LED (de 0 a 360 km/h) con marcas cada 40
	const float Kmh = FMath::Clamp(VelocidadMostrada, 0.f, VelocidadEsfera);
	const float RadioVel = R - 30.f * Escala;
	FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Arco(C, RadioVel, AnguloInicio, AnguloInicio + Barrido, 80),
		ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.1f), true, 2.f * Escala);
	if (Kmh > 1.f)
	{
		FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Arco(C, RadioVel, AnguloInicio, AnguloInicio + Barrido * Kmh / VelocidadEsfera, FMath::CeilToInt(Kmh / 5.f)),
			ESlateDrawEffect::None, ColorAcento, true, 3.f * Escala);
		// punta brillante
		Caja2D(Polar(C, RadioVel, AnguloInicio + Barrido * Kmh / VelocidadEsfera), FVector2D(8.f, 8.f) * Escala, &Disco, FLinearColor(0.75f, 1.f, 1.f), Capa + 5);
	}
	for (int32 V = 0; V <= (int32)VelocidadEsfera; V += 40)
	{
		const float A = AnguloInicio + Barrido * V / VelocidadEsfera;
		const TArray<FVector2D> Marca = { Polar(C, RadioVel - 4.f * Escala, A), Polar(C, RadioVel - 9.f * Escala, A) };
		FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Marca, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, V >= 320 ? 0.6f : 0.35f), true, 1.5f);
	}

	if (!Coche)
	{
		return Capa + 6;
	}

	// Marcha grande en el centro y la velocidad debajo
	const int32 Marcha = Coche->GetMarcha();
	const FString TxtMarcha = Marcha < 0 ? TEXT("R") : (Marcha == 0 ? TEXT("N") : FString::FromInt(Marcha));
	const FLinearColor ColMarcha = RevolucionesMostradas > 0.82f ? FLinearColor(1.f, 0.3f, 0.2f) : FLinearColor::White;
	Texto(TxtMarcha, C + FVector2D(0.f, -14.f) * Escala, EstiloUI::FuenteCifras(Tam_(62)), ColMarcha, Capa + 9);
	Texto(FString::FromInt(FMath::RoundToInt(Coche->GetVelocidadKmh())), C + FVector2D(0.f, 42.f) * Escala, EstiloUI::FuenteCifras(Tam_(26)), FLinearColor::White, Capa + 9);
	Texto(TEXT("KM/H"), C + FVector2D(0.f, 63.f) * Escala, EstiloUI::Fuente(Tam_(9)), FLinearColor(0.55f, 0.62f, 0.7f), Capa + 9);

	const ACocheF1* F1 = Cast<ACocheF1>(Coche);
	if (F1)
	{
		// DRS y limitador de boxes en el hueco de abajo, como pastillas
		const FVector2D PosDrs = C + FVector2D(-34.f, 92.f) * Escala;
		const FVector2D PosPit = C + FVector2D(34.f, 92.f) * Escala;
		const FVector2D TamChip = FVector2D(50.f, 20.f) * Escala;
		const bool bDRS = F1->IsDRSAbierto();
		Caja2D(PosDrs, TamChip, &Caja, bDRS ? FLinearColor(0.1f, 0.85f, 0.35f, 0.95f) : FLinearColor(1.f, 1.f, 1.f, 0.07f), Capa + 8);
		Texto(TEXT("DRS"), PosDrs, EstiloUI::Fuente(Tam_(11)), bDRS ? FLinearColor(0.01f, 0.06f, 0.02f) : FLinearColor(0.55f, 0.6f, 0.66f), Capa + 9);
		const bool bPit = F1->IsLimitadorBoxes();
		const bool bLatePit = bPit && FMath::Fmod(Ahora, 0.8f) < 0.5f;
		Caja2D(PosPit, TamChip, &Caja, bPit ? (bLatePit ? FLinearColor(1.f, 0.8f, 0.05f, 0.95f) : FLinearColor(0.6f, 0.45f, 0.02f, 0.95f)) : FLinearColor(1.f, 1.f, 1.f, 0.07f), Capa + 8);
		Texto(TEXT("PIT"), PosPit, EstiloUI::Fuente(Tam_(11)), bPit ? FLinearColor(0.06f, 0.04f, 0.f) : FLinearColor(0.55f, 0.6f, 0.66f), Capa + 9);

		// rueda pinchada: aviso rojo sobre la marcha
		if (F1->GetRuedaPinchada() >= 0 && FMath::Fmod(Ahora, 0.6f) < 0.35f)
		{
			Texto(TEXT("PINCHAZO"), C + FVector2D(0.f, -62.f) * Escala, EstiloUI::Fuente(Tam_(11)), FLinearColor(1.f, 0.15f, 0.1f), Capa + 9);
		}
	}
	return Capa + 10;
}
