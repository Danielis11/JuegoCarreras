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

	auto Caja2D = [&](const FVector2D& Centro, const FVector2D& Medida, const FSlateBrush* Pincel, const FLinearColor& Color, int32 L)
	{
		FSlateDrawElement::MakeBox(Out, L, Geo.ToPaintGeometry(FVector2f(Medida), FSlateLayoutTransform(FVector2f(Centro - Medida * 0.5f))),
			Pincel, ESlateDrawEffect::None, Color);
	};
	const TSharedRef<FSlateFontMeasure> Medir = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
	auto Texto = [&](const FString& S, const FVector2D& Centro, int32 Puntos, const FLinearColor& Color, int32 L, bool bNegrita = true)
	{
		const FSlateFontInfo F = EstiloUI::Fuente(FMath::Max(6, FMath::RoundToInt(Puntos * Escala)), bNegrita);
		const FVector2D M = Medir->Measure(S, F);
		FSlateDrawElement::MakeText(Out, L, Geo.ToPaintGeometry(FVector2f(M), FSlateLayoutTransform(FVector2f(Centro - M * 0.5f))),
			S, F, ESlateDrawEffect::None, Color);
	};

	// Esfera: disco oscuro con aro
	Caja2D(C, FVector2D(2 * R, 2 * R), &Disco, FLinearColor(0.01f, 0.015f, 0.025f, 0.78f), Capa + 1);
	FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Arco(C, R - 1.f, 0.f, 360.f, 72), ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.18f), true, 2.f);

	// Marcas cada 20 km/h, numeros cada 40
	for (int32 V = 0; V <= (int32)VelocidadEsfera; V += 20)
	{
		const float A = AnguloInicio + Barrido * V / VelocidadEsfera;
		const bool bGrande = V % 40 == 0;
		const TArray<FVector2D> Marca = { Polar(C, R - 8.f * Escala, A), Polar(C, R - (bGrande ? 22.f : 15.f) * Escala, A) };
		FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Marca, ESlateDrawEffect::None,
			V >= 300 ? FLinearColor(1.f, 0.25f, 0.15f) : FLinearColor(0.85f, 0.88f, 0.92f), true, bGrande ? 2.5f : 1.5f);
		if (bGrande)
		{
			Texto(FString::FromInt(V), Polar(C, R - 36.f * Escala, A), 10, FLinearColor(0.8f, 0.83f, 0.88f), Capa + 3, false);
		}
	}

	const float Kmh = FMath::Clamp(VelocidadMostrada, 0.f, VelocidadEsfera);
	const float AnguloAguja = AnguloInicio + Barrido * Kmh / VelocidadEsfera;
	// Arco de velocidad recorrida (turquesa, por fuera)
	if (Kmh > 1.f)
	{
		FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Arco(C, R - 4.f * Escala, AnguloInicio, AnguloAguja, FMath::CeilToInt(Kmh / 6.f)),
			ESlateDrawEffect::None, ColorAcento, true, 5.f * Escala);
	}
	// Revoluciones: arco interior que pasa de verde a rojo, con la zona roja marcada
	const float RadioRpm = R - 50.f * Escala;
	FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Arco(C, RadioRpm, AnguloInicio, AnguloInicio + Barrido, 60),
		ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, 0.08f), true, 6.f * Escala);
	FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Arco(C, RadioRpm, AnguloInicio + Barrido * 0.88f, AnguloInicio + Barrido, 10),
		ESlateDrawEffect::None, FLinearColor(0.6f, 0.05f, 0.05f, 0.7f), true, 6.f * Escala);
	const int32 Trozos = 30;
	for (int32 i = 0; i < Trozos; ++i)
	{
		const float T0 = (float)i / Trozos;
		if (T0 >= RevolucionesMostradas)
		{
			break;
		}
		const float T1 = FMath::Min((float)(i + 1) / Trozos, RevolucionesMostradas);
		const FLinearColor Col = T0 < 0.7f ? FLinearColor(0.2f, 0.9f, 0.35f) : (T0 < 0.88f ? FLinearColor(1.f, 0.8f, 0.1f) : FLinearColor(1.f, 0.1f, 0.1f));
		FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Arco(C, RadioRpm, AnguloInicio + Barrido * T0, AnguloInicio + Barrido * T1, 2),
			ESlateDrawEffect::None, Col, true, 6.f * Escala);
	}

	// Aguja
	const TArray<FVector2D> Aguja = { Polar(C, -14.f * Escala, AnguloAguja), Polar(C, R - 12.f * Escala, AnguloAguja) };
	FSlateDrawElement::MakeLines(Out, Capa + 6, Todo, Aguja, ESlateDrawEffect::None, ColorAguja, true, 3.5f * Escala);
	Caja2D(C, FVector2D(18.f, 18.f) * Escala, &Disco, FLinearColor(0.08f, 0.09f, 0.1f), Capa + 7);
	Caja2D(C, FVector2D(8.f, 8.f) * Escala, &Disco, ColorAguja, Capa + 8);

	if (!Coche)
	{
		return Capa + 8;
	}

	// Velocidad y marcha
	Texto(FString::FromInt(FMath::RoundToInt(Coche->GetVelocidadKmh())), C + FVector2D(0.f, -30.f) * Escala, 30, FLinearColor::White, Capa + 9);
	Texto(TEXT("KM/H"), C + FVector2D(0.f, -8.f) * Escala, 9, FLinearColor(0.6f, 0.65f, 0.7f), Capa + 9, false);
	const int32 Marcha = Coche->GetMarcha();
	const FString TxtMarcha = Marcha < 0 ? TEXT("R") : (Marcha == 0 ? TEXT("N") : FString::FromInt(Marcha));
	Caja2D(C + FVector2D(0.f, 30.f) * Escala, FVector2D(40.f, 40.f) * Escala, &Caja, FLinearColor(1.f, 1.f, 1.f, 0.1f), Capa + 8);
	Texto(TxtMarcha, C + FVector2D(0.f, 30.f) * Escala, 24, RevolucionesMostradas > 0.9f ? FLinearColor(1.f, 0.2f, 0.15f) : ColorAcento, Capa + 9);

	const ACocheF1* F1 = Cast<ACocheF1>(Coche);
	if (F1)
	{
		// DRS a la izquierda de la marcha, limitador de boxes a la derecha
		const bool bDRS = F1->IsDRSAbierto();
		Caja2D(C + FVector2D(-46.f, 30.f) * Escala, FVector2D(38.f, 18.f) * Escala, &Caja,
			bDRS ? FLinearColor(0.1f, 0.8f, 0.25f, 0.95f) : FLinearColor(1.f, 1.f, 1.f, 0.08f), Capa + 8);
		Texto(TEXT("DRS"), C + FVector2D(-46.f, 30.f) * Escala, 9, bDRS ? FLinearColor::Black : FLinearColor(0.6f, 0.6f, 0.65f), Capa + 9);
		const bool bPit = F1->IsLimitadorBoxes();
		Caja2D(C + FVector2D(46.f, 30.f) * Escala, FVector2D(38.f, 18.f) * Escala, &Caja,
			bPit ? FLinearColor(1.f, 0.8f, 0.05f, 0.95f) : FLinearColor(1.f, 1.f, 1.f, 0.08f), Capa + 8);
		Texto(TEXT("PIT"), C + FVector2D(46.f, 30.f) * Escala, 9, bPit ? FLinearColor::Black : FLinearColor(0.6f, 0.6f, 0.65f), Capa + 9);

		// Las cuatro ruedas en el hueco de abajo: color por desgaste, negra con borde rojo si esta pinchada
		const FVector2D Base = C + FVector2D(0.f, R - 26.f * Escala);
		const FVector2D TamRueda = FVector2D(9.f, 14.f) * Escala;
		const FLinearColor Col = ColorDesgaste(F1->GetDesgaste());
		const FVector2D Pos[4] = { {-10.f, -10.f}, {10.f, -10.f}, {-11.f, 9.f}, {11.f, 9.f} };
		for (int32 i = 0; i < 4; ++i)
		{
			const FVector2D P = Base + Pos[i] * Escala;
			if (F1->GetRuedaPinchada() == i)
			{
				const bool bParpadeo = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.6f) < 0.3f;
				Caja2D(P, TamRueda + FVector2D(4.f, 4.f), &Caja, bParpadeo ? FLinearColor(1.f, 0.1f, 0.1f) : FLinearColor(0.3f, 0.f, 0.f), Capa + 8);
				Caja2D(P, TamRueda, &Caja, FLinearColor(0.03f, 0.03f, 0.03f), Capa + 9);
			}
			else
			{
				Caja2D(P, TamRueda, &Caja, Col, Capa + 9);
			}
		}
		// chasis
		Caja2D(Base, FVector2D(5.f, 26.f) * Escala, &Caja, FLinearColor(0.7f, 0.72f, 0.78f, 0.8f), Capa + 9);
		Texto(FString::Printf(TEXT("%d%%"), FMath::RoundToInt(F1->GetDesgaste() * 100.f)), Base + FVector2D(0.f, 21.f) * Escala, 8,
			ACocheF1::ColorNeumatico(F1->GetNeumatico()), Capa + 9);
	}
	return Capa + 10;
}
