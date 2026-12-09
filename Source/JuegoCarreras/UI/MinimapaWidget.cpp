#include "UI/MinimapaWidget.h"
#include "Core/Medidor.h"
#include "UI/Escuderias.h"
#include "Carrera/CarreraGameMode.h"
#include "Carrera/CarreraCheckpoint.h"
#include "Vehiculos/CarreraVehiculo.h"

#include "EngineUtils.h"
#include "Rendering/DrawElements.h"

UMinimapaWidget::UMinimapaWidget(const FObjectInitializer& Inicializador)
	: Super(Inicializador)
{
	Disco.DrawAs = ESlateBrushDrawType::RoundedBox;
	Disco.OutlineSettings.RoundingType = ESlateBrushRoundingType::HalfHeightRadius;
	Disco.TintColor = FSlateColor(FLinearColor::White);
}

namespace
{
	// vista cenital: arriba = +X del mundo, derecha = +Y
	FVector2D Cenital(const FVector& P) { return FVector2D(P.Y, -P.X); }
}

FVector2D UMinimapaWidget::AMapa(const FVector& P) const
{
	const FVector2D Q = Cenital(P);
	const FVector2D R(Q.X * Coseno - Q.Y * Seno, Q.X * Seno + Q.Y * Coseno);
	return (R - Minimo) * EscalaMapa + Desfase;
}

void UMinimapaWidget::Preparar(const ACarreraGameMode* GM, const FVector2D& Tam) const
{
	const TArray<FVector>& T = GM->GetTrazado();
	// giro que deja el circuito con la caja mas pequena respecto al recuadro (asi se ve lo mas grande posible)
	float MejorAng = 0.f, MejorEsc = 0.f;
	for (int32 g = 0; g < 180; g += 3)
	{
		const float A = FMath::DegreesToRadians((float)g);
		const float c = FMath::Cos(A), s = FMath::Sin(A);
		FVector2D Mn(1e12, 1e12), Mx(-1e12, -1e12);
		for (int32 i = 0; i < T.Num(); i += 2)
		{
			const FVector2D Q = Cenital(T[i]);
			const FVector2D R(Q.X * c - Q.Y * s, Q.X * s + Q.Y * c);
			Mn = FVector2D(FMath::Min(Mn.X, R.X), FMath::Min(Mn.Y, R.Y));
			Mx = FVector2D(FMath::Max(Mx.X, R.X), FMath::Max(Mx.Y, R.Y));
		}
		const FVector2D Caja = Mx - Mn;
		const float Esc = FMath::Min(Tam.X / FMath::Max(1.f, Caja.X), Tam.Y / FMath::Max(1.f, Caja.Y));
		// preferencia ligera por el giro 0 (el circuito tal cual se ve desde arriba)
		if (Esc > MejorEsc * (g == 0 ? 1.f : 1.04f))
		{
			MejorEsc = Esc;
			MejorAng = A;
		}
	}
	Coseno = FMath::Cos(MejorAng);
	Seno = FMath::Sin(MejorAng);
	FVector2D Mn(1e12, 1e12), Mx(-1e12, -1e12);
	for (const FVector& P : T)
	{
		const FVector2D Q = Cenital(P);
		const FVector2D R(Q.X * Coseno - Q.Y * Seno, Q.X * Seno + Q.Y * Coseno);
		Mn = FVector2D(FMath::Min(Mn.X, R.X), FMath::Min(Mn.Y, R.Y));
		Mx = FVector2D(FMath::Max(Mx.X, R.X), FMath::Max(Mx.Y, R.Y));
	}
	const float Margen = 14.f;
	const FVector2D Util = Tam - FVector2D(2.f * Margen, 2.f * Margen);
	const FVector2D Caja = Mx - Mn;
	EscalaMapa = FMath::Min(Util.X / FMath::Max(1.f, Caja.X), Util.Y / FMath::Max(1.f, Caja.Y));
	Minimo = Mn;
	Desfase = FVector2D(Margen, Margen) + (Util - Caja * EscalaMapa) * 0.5f;
	Linea.Reset();
	for (const FVector& P : T)
	{
		Linea.Add(AMapa(P));
	}
	const FVector2D Primero = Linea[0];
	Linea.Add(Primero);
	// sectores: tercios de la vuelta medidos desde la meta
	const TArray<float>& Dist = GM->GetDistanciasTrazado();
	const float Largo = GM->GetLongitudVuelta();
	int32 IdxMeta = 0;
	for (TActorIterator<ACarreraCheckpoint> It(GetWorld()); It; ++It)
	{
		if (It->EsMeta())
		{
			IdxMeta = GM->PuntoTrazadoCercano(It->GetActorLocation());
			break;
		}
	}
	SectorPunto.SetNumZeroed(Linea.Num());
	DrsPunto.Init(false, Linea.Num());
	if (Dist.Num() == T.Num() && Largo > 0.f && Dist.IsValidIndex(IdxMeta))
	{
		for (int32 i = 0; i < Linea.Num(); ++i)
		{
			const float F = FMath::Fmod(Dist[i % T.Num()] - Dist[IdxMeta] + 2.f * Largo, Largo) / Largo;
			SectorPunto[i] = (uint8)FMath::Clamp(FMath::FloorToInt(F * 3.f), 0, 2);
		}
	}
	// zonas de DRS: tramos de al menos 350 m donde el trazado se hace a mas de 250 km/h
	const TArray<float>& Vel = GM->GetVelocidadesTrazado();
	if (Vel.Num() == T.Num() && Dist.Num() == T.Num())
	{
		const float Minima = 250.f / 0.036f;
		int32 i = 0;
		const int32 N = T.Num();
		// empezar en un punto lento para no partir una recta en dos
		int32 Inicio = 0;
		while (Inicio < N && Vel[Inicio] >= Minima) { ++Inicio; }
		for (int32 k = 0; k < N; )
		{
			const int32 a = (Inicio + k) % N;
			if (Vel[a] < Minima) { ++k; continue; }
			int32 Fin = k;
			float Recorrido = 0.f;
			while (Fin + 1 < N && Vel[(Inicio + Fin + 1) % N] >= Minima)
			{
				Recorrido += FVector::Dist2D(T[(Inicio + Fin) % N], T[(Inicio + Fin + 1) % N]);
				++Fin;
			}
			if (Recorrido >= 35000.f)
			{
				for (int32 m = k; m <= Fin; ++m) { DrsPunto[(Inicio + m) % N] = true; }
			}
			k = Fin + 1;
		}
		DrsPunto.Last() = DrsPunto[0];
		(void)i;
	}
	Boxes.Reset();
	for (const FVector& P : GM->GetCarrilBoxes())
	{
		Boxes.Add(AMapa(P));
	}
	PuntosCacheados = T.Num();
}

int32 UMinimapaWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geo, const FSlateRect& Culling,
	FSlateWindowElementList& Out, int32 Capa, const FWidgetStyle& Estilo, bool bPadreActivo) const
{
	Medidor::FTramo TramoMedidor(Medidor::Minimapa);
	Capa = Super::NativePaint(Args, Geo, Culling, Out, Capa, Estilo, bPadreActivo);

	UWorld* W = GetWorld();
	const ACarreraGameMode* GM = W ? W->GetAuthGameMode<ACarreraGameMode>() : nullptr;
	const APawn* Propio = GetOwningPlayerPawn();
	if (!GM || GM->GetTrazado().Num() < 3)
	{
		return Capa;
	}
	const FVector2D Tam = Geo.GetLocalSize();
	if (PuntosCacheados != GM->GetTrazado().Num() || Linea.Num() < 3)
	{
		Preparar(GM, Tam);
	}
	const FPaintGeometry Todo = Geo.ToPaintGeometry();
	const float Esc = FMath::Clamp(FMath::Min(Tam.X, Tam.Y) / 260.f, 0.6f, 1.6f);

	// Pista: sombra ancha y difusa, filo oscuro y linea clara fina
	FSlateDrawElement::MakeLines(Out, Capa + 1, Todo, Linea, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.22f), true, 11.f * Esc);
	FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Linea, ESlateDrawEffect::None, FLinearColor(0.f, 0.01f, 0.03f, 0.75f), true, 6.f * Esc);
	// zonas de DRS: banda verde translucida bajo la linea
	{
		TArray<FVector2D> Tramo;
		auto Volcar = [&]()
		{
			if (Tramo.Num() > 1)
			{
				FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Tramo, ESlateDrawEffect::None, FLinearColor(0.15f, 1.f, 0.45f, 0.55f), true, 8.f * Esc);
			}
			Tramo.Reset();
		};
		for (int32 i = 0; i < Linea.Num(); ++i)
		{
			if (DrsPunto.IsValidIndex(i) && DrsPunto[i]) { Tramo.Add(Linea[i]); } else { Volcar(); }
		}
		Volcar();
	}
	// linea clara teñida por sector (rojo, azul, amarillo suaves) con una marca en cada cambio de sector
	static const FLinearColor ColoresSector[3] = { FLinearColor(1.f, 0.55f, 0.55f), FLinearColor(0.55f, 0.8f, 1.f), FLinearColor(1.f, 0.88f, 0.45f) };
	{
		TArray<FVector2D> Tramo;
		int32 SectorTramo = SectorPunto.Num() ? SectorPunto[0] : 0;
		for (int32 i = 0; i < Linea.Num(); ++i)
		{
			const int32 Sc = SectorPunto.IsValidIndex(i) ? SectorPunto[i] : 0;
			if (Sc != SectorTramo && Tramo.Num() > 0)
			{
				Tramo.Add(Linea[i]);
				FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Tramo, ESlateDrawEffect::None, ColoresSector[SectorTramo], true, 2.6f * Esc);
				// marca del cambio de sector
				const FVector2D Dir = (Linea[FMath::Min(i + 1, Linea.Num() - 1)] - Linea[FMath::Max(i - 1, 0)]).GetSafeNormal();
				const FVector2D Perp(-Dir.Y, Dir.X);
				const TArray<FVector2D> Marca = { Linea[i] - Perp * 6.f * Esc, Linea[i] + Perp * 6.f * Esc };
				FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Marca, ESlateDrawEffect::None, FLinearColor::White, true, 2.f * Esc);
				Tramo.Reset();
				SectorTramo = Sc;
			}
			Tramo.Add(Linea[i]);
		}
		if (Tramo.Num() > 1)
		{
			FSlateDrawElement::MakeLines(Out, Capa + 3, Todo, Tramo, ESlateDrawEffect::None, ColoresSector[SectorTramo], true, 2.6f * Esc);
		}
	}
	// carril de boxes: punteado gris
	for (int32 i = 0; i + 1 < Boxes.Num(); i += 2)
	{
		const TArray<FVector2D> Tr = { Boxes[i], Boxes[i + 1] };
		FSlateDrawElement::MakeLines(Out, Capa + 2, Todo, Tr, ESlateDrawEffect::None, FLinearColor(0.6f, 0.65f, 0.72f, 0.7f), true, 1.6f * Esc);
	}

	auto Punto = [&](const FVector2D& P, float D, const FLinearColor& Color, int32 L)
	{
		FSlateDrawElement::MakeBox(Out, L, Geo.ToPaintGeometry(FVector2f(D, D), FSlateLayoutTransform(FVector2f(P.X - D * 0.5f, P.Y - D * 0.5f))),
			&Disco, ESlateDrawEffect::None, Color);
	};

	// Meta: barra corta atravesada con cuadros blanco/negro
	for (TActorIterator<ACarreraCheckpoint> It(W); It; ++It)
	{
		if (!It->EsMeta())
		{
			continue;
		}
		const FVector2D M = AMapa(It->GetActorLocation());
		const FVector2D Dir = (AMapa(It->GetActorLocation() + It->GetActorForwardVector() * 1000.f) - M).GetSafeNormal();
		const FVector2D Perp(-Dir.Y, Dir.X);
		const float Largo = 7.f * Esc;
		for (int32 k = -2; k < 2; ++k)
		{
			const TArray<FVector2D> Tr = { M + Perp * (Largo * k / 2.f), M + Perp * (Largo * (k + 1) / 2.f) };
			FSlateDrawElement::MakeLines(Out, Capa + 4, Todo, Tr, ESlateDrawEffect::None, (k % 2 == 0) ? FLinearColor::White : FLinearColor::Black, true, 3.f * Esc);
		}
		break;
	}

	// Coches: punto con el color de su escuderia y filo oscuro (los del final por debajo)
	const float Tiempo = W->GetRealTimeSeconds();
	for (TActorIterator<ACarreraVehiculo> It(W); It; ++It)
	{
		if (*It == Propio || !It->GetController())
		{
			continue;
		}
		const FVector2D S = AMapa(It->GetActorLocation());
		const FLinearColor Color = It->EsBot() ? Escuderias::Acento(Escuderias::De(It->GetClass()->GetName())) : FLinearColor(0.2f, 0.65f, 1.f);
		Punto(S, 10.f * Esc, FLinearColor(0.f, 0.f, 0.02f, 0.85f), Capa + 5);
		Punto(S, 6.5f * Esc, Color, Capa + 6);
	}

	// Coche propio: pulso, aro blanco y centro amarillo
	if (Propio)
	{
		const FVector2D S = AMapa(Propio->GetActorLocation());
		const float Fase = FMath::Fmod(Tiempo, 1.4f) / 1.4f;
		Punto(S, (12.f + 18.f * Fase) * Esc, FLinearColor(1.f, 0.85f, 0.1f, 0.45f * (1.f - Fase)), Capa + 7);
		Punto(S, 15.f * Esc, FLinearColor(0.f, 0.f, 0.02f, 0.9f), Capa + 8);
		Punto(S, 12.f * Esc, FLinearColor::White, Capa + 9);
		Punto(S, 8.f * Esc, FLinearColor(1.f, 0.82f, 0.05f), Capa + 10);
	}
	return Capa + 10;
}
