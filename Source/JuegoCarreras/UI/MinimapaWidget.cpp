#include "UI/MinimapaWidget.h"
#include "Carrera/CarreraGameMode.h"
#include "Carrera/CarreraCheckpoint.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "EngineUtils.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

UMinimapaWidget::UMinimapaWidget(const FObjectInitializer& Inicializador)
	: Super(Inicializador)
{
	Disco.DrawAs = ESlateBrushDrawType::RoundedBox;
	Disco.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Disco.TintColor = FSlateColor(FLinearColor::White);
}

int32 UMinimapaWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Culling,
	FSlateWindowElementList& Out, int32 Capa, const FWidgetStyle& Estilo, bool bPadreActivo) const
{
	Capa = Super::NativePaint(Args, Geo, Culling, Out, Capa, Estilo, bPadreActivo);

	UWorld* W = GetWorld();
	const ACarreraGameMode* GM = W ? W->GetAuthGameMode<ACarreraGameMode>() : nullptr;
	const APawn* Propio = GetOwningPlayerPawn();
	if (!GM || GM->GetTrazado().Num() < 3 || !Propio)
	{
		return Capa;
	}
	const FVector2D Tam = Geo.GetLocalSize();
	const float Lado = FMath::Min(Tam.X, Tam.Y);
	const FVector2D C = Tam * 0.5f;
	const float R = Lado * 0.5f - 3.f;
	const FPaintGeometry Todo = Geo.ToPaintGeometry();

	// Radar centrado en el coche y girado con el: lo de delante siempre arriba
	const FVector Centro = Propio->GetActorLocation();
	const float Yaw = FMath::DegreesToRadians(Propio->GetActorRotation().Yaw);
	const FVector2D Frente(FMath::Cos(Yaw), FMath::Sin(Yaw));
	const FVector2D Derecha(-Frente.Y, Frente.X);
	// mas rapido = se ve mas lejos (de 250 a 450 m de radio)
	const float Kmh = Propio->GetVelocity().Size() * 0.036f;
	const float Alcance = FMath::GetMappedRangeValueClamped(FVector2D(60.f, 260.f), FVector2D(25000.f, 45000.f), Kmh);
	const float Escala = R / Alcance;
	auto APantalla = [&](const FVector& P)
	{
		const FVector2D Rel(P.X - Centro.X, P.Y - Centro.Y);
		return C + FVector2D(FVector2D::DotProduct(Rel, Derecha), -FVector2D::DotProduct(Rel, Frente)) * Escala;
	};
	auto Dentro = [&](const FVector2D& S, float Margen) { return FVector2D::DistSquared(S, C) < FMath::Square(R - Margen); };

	// Fondo redondo y aro
	FSlateDrawElement::MakeBox(Out, Capa + 1, Geo.ToPaintGeometry(FVector2f(2 * R, 2 * R), FSlateLayoutTransform(FVector2f(C - FVector2D(R, R)))),
		&Disco, ESlateDrawEffect::None, FLinearColor(0.01f, 0.02f, 0.03f, 0.72f));
	TArray<FVector2D> Aro;
	for (int32 i = 0; i <= 64; ++i)
	{
		const float A = 2.f * PI * i / 64.f;
		Aro.Add(C + FVector2D(FMath::Cos(A), FMath::Sin(A)) * (R - 1.f));
	}
	FSlateDrawElement::MakeLines(Out, Capa + 8, Todo, Aro, ESlateDrawEffect::None, FLinearColor(0.15f, 0.85f, 0.95f, 0.8f), true, 2.f);

	// Lineas recortadas al circulo: se cortan en tramos donde salen del radar
	auto DibujarRecortada = [&](const TArray<FVector>& P, bool bCerrada, const FLinearColor& Color, float Grosor, int32 L)
	{
		TArray<FVector2D> Tramo;
		const int32 N = P.Num() + (bCerrada ? 1 : 0);
		for (int32 k = 0; k < N; ++k)
		{
			const FVector2D S = APantalla(P[k % P.Num()]);
			if (Dentro(S, Grosor))
			{
				Tramo.Add(S);
			}
			else
			{
				if (Tramo.Num() > 1)
				{
					FSlateDrawElement::MakeLines(Out, L, Todo, Tramo, ESlateDrawEffect::None, Color, true, Grosor);
				}
				Tramo.Reset();
			}
		}
		if (Tramo.Num() > 1)
		{
			FSlateDrawElement::MakeLines(Out, L, Todo, Tramo, ESlateDrawEffect::None, Color, true, Grosor);
		}
	};
	const float AnchoPista = FMath::Clamp(GM->GetMedioAnchoAsfalto() * 2.f * Escala, 4.f, 14.f);
	DibujarRecortada(GM->GetCarrilBoxes(), false, FLinearColor(0.45f, 0.47f, 0.5f, 0.9f), FMath::Max(2.f, AnchoPista * 0.5f), Capa + 2);
	DibujarRecortada(GM->GetTrazado(), true, FLinearColor(0.f, 0.f, 0.f, 0.9f), AnchoPista + 3.f, Capa + 3);
	DibujarRecortada(GM->GetTrazado(), true, FLinearColor(0.85f, 0.87f, 0.9f, 1.f), AnchoPista, Capa + 4);

	const FSlateBrush* Pincel = FCoreStyle::Get().GetBrush("GenericWhiteBox");
	auto Cuadro = [&](const FVector2D& P, float L, const FLinearColor& Color, int32 Cp)
	{
		FSlateDrawElement::MakeBox(Out, Cp, Geo.ToPaintGeometry(FVector2f(L, L), FSlateLayoutTransform(FVector2f(P.X - L * 0.5f, P.Y - L * 0.5f))),
			Pincel, ESlateDrawEffect::None, Color);
	};
	auto Punto = [&](const FVector2D& P, float L, const FLinearColor& Color, int32 Cp)
	{
		FSlateDrawElement::MakeBox(Out, Cp, Geo.ToPaintGeometry(FVector2f(L, L), FSlateLayoutTransform(FVector2f(P.X - L * 0.5f, P.Y - L * 0.5f))),
			&Disco, ESlateDrawEffect::None, Color);
	};

	// Meta: cuadros blanco y negro
	for (TActorIterator<ACarreraCheckpoint> It(W); It; ++It)
	{
		if (It->EsMeta())
		{
			const FVector2D M = APantalla(It->GetActorLocation());
			if (Dentro(M, 6.f))
			{
				Cuadro(M, 9.f, FLinearColor::White, Capa + 5);
				Cuadro(M, 4.5f, FLinearColor::Black, Capa + 6);
			}
			break;
		}
	}

	// Rivales: puntos (bots blancos, el otro jugador azul); si estan fuera, pegados al borde
	for (TActorIterator<ACarreraVehiculo> It(W); It; ++It)
	{
		if (*It == Propio || !It->GetController())
		{
			continue;
		}
		FVector2D S = APantalla(It->GetActorLocation());
		const bool bFuera = !Dentro(S, 6.f);
		if (bFuera)
		{
			S = C + (S - C).GetSafeNormal() * (R - 6.f);
		}
		const FLinearColor Color = It->EsBot() ? FLinearColor(0.95f, 0.95f, 0.95f, bFuera ? 0.5f : 1.f) : FLinearColor(0.15f, 0.6f, 1.f, 1.f);
		Punto(S, 9.f, FLinearColor::Black, Capa + 6);
		Punto(S, 6.5f, Color, Capa + 7);
	}

	// Coche propio: flecha en el centro apuntando arriba
	const float F = FMath::Max(7.f, R * 0.07f);
	const TArray<FVector2D> Flecha = { C + FVector2D(0.f, -F * 1.3f), C + FVector2D(F, F), C + FVector2D(0.f, F * 0.45f), C + FVector2D(-F, F), C + FVector2D(0.f, -F * 1.3f) };
	FSlateDrawElement::MakeLines(Out, Capa + 9, Todo, Flecha, ESlateDrawEffect::None, FLinearColor::Black, true, 5.f);
	FSlateDrawElement::MakeLines(Out, Capa + 10, Todo, Flecha, ESlateDrawEffect::None, FLinearColor(1.f, 0.8f, 0.05f), true, 2.5f);
	return Capa + 10;
}
