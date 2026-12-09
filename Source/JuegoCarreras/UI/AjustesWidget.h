#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AjustesWidget.generated.h"

class UBorder;
class UButton;
class UTextBlock;
class UVerticalBox;

DECLARE_MULTICAST_DELEGATE(FAlCerrarAjustes);

/**
 * Pantalla de ajustes compartida por el menu principal y el menu de pausa: categorias (graficos, sonido,
 * controles, accesibilidad), filas con flechas y barras, una explicacion de cada opcion y la tabla de controles.
 * Se maneja con teclado, mando o raton; todo se aplica y se guarda al momento.
 */
UCLASS()
class JUEGOCARRERAS_API UAjustesWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Se llama al pulsar VOLVER o ESC. */
	FAlCerrarAjustes AlCerrar;

	/** Abre en una categoria (0 graficos, 1 sonido, 2 controles, 3 accesibilidad). */
	void Abrir(int32 Categoria);

	/** Teclas (el menu principal se las pasa cuando esta pantalla esta abierta). Devuelve si la ha usado. */
	bool ProcesarTecla(const FKey& Tecla);

protected:
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

private:
	struct FOpcion
	{
		int32 Categoria = 0;
		FText Etiqueta;
		FText Descripcion;
		TFunction<void(int32)> Cambiar;
		TFunction<FText()> Valor;
		/** 0..1 para dibujar una barra; negativo si no lleva barra. */
		TFunction<float()> Barra;
	};
	struct FFilaVisual
	{
		UBorder* Fondo = nullptr;
		UBorder* Marca = nullptr;
		UTextBlock* Etiqueta = nullptr;
		UTextBlock* Valor = nullptr;
		UButton* Menos = nullptr;
		UButton* Mas = nullptr;
		UButton* Zona = nullptr;
		TArray<UBorder*> Segmentos;
	};

	void CrearOpciones();
	UWidget* CrearFila(int32 Indice);
	void Refrescar();
	void Cambiar(int32 Delta);
	void Mover(int32 Delta);
	void ElegirCategoria(int32 Nueva);

	UFUNCTION() void AlClicMenos();
	UFUNCTION() void AlClicMas();
	UFUNCTION() void AlClicCategoria();
	UFUNCTION() void AlClicVolver();

	TArray<FOpcion> Opciones;
	TArray<FFilaVisual> Filas;
	int32 Categoria = 0;
	int32 Activa = 0;
	FVector2D UltimoRaton = FVector2D::ZeroVector;
	float Aparicion = 0.f;

	UPROPERTY() TArray<TObjectPtr<UWidget>> Retenidos;
	UPROPERTY() TArray<TObjectPtr<UButton>> BotonesCategoria;
	UPROPERTY() TArray<TObjectPtr<UBorder>> FondosCategoria;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> TxtCategoria;
	UPROPERTY() TObjectPtr<UTextBlock> TxtTituloInfo;
	UPROPERTY() TObjectPtr<UTextBlock> TxtInfo;
	UPROPERTY() TObjectPtr<UWidget> TablaControles;
	UPROPERTY() TObjectPtr<UWidget> Panel;
};
