#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "InputActionValue.h"
#include "CarreraPlayerController.generated.h"

class UUserWidget;
class UInputAction;
class UInputMappingContext;

/** Muestra el HUD de la carrera y gestiona la pausa (P / Esc / Start). */
UCLASS()
class JUEGOCARRERAS_API ACarreraPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	ACarreraPlayerController();

	/** Widget del HUD. Por defecto el HUD en C++ (UHUDCarreraWidget); puedes poner uno tuyo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "UI")
	TSubclassOf<UUserWidget> ClaseHUD;

	UPROPERTY(BlueprintReadOnly, Category = "UI")
	TObjectPtr<UUserWidget> HUD;

	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void AlternarPausa();

	UFUNCTION(BlueprintPure, Category = "Carrera")
	bool EstaEnPausa() const;

	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void ReiniciarCarrera();

	UFUNCTION(BlueprintCallable, Category = "Carrera")
	void IrAlMenu();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void MostrarCursor(bool bMostrar);

protected:
	virtual void BeginPlay() override;
	virtual void SetupInputComponent() override;
	/** El jugador 2 recibe su LocalPlayer despues de BeginPlay: el HUD se crea aqui si falto. */
	virtual void ReceivedPlayer() override;

	void CrearHUD();

private:
	UPROPERTY() TObjectPtr<UInputAction> AccionPausa;
	UPROPERTY() TObjectPtr<UInputMappingContext> ContextoUI;

	// Pantalla dividida: el teclado solo llega al J1, que pasa las flechas al coche del J2
	UPROPERTY() TObjectPtr<UInputMappingContext> ContextoJ2;
	UPROPERTY() TObjectPtr<UInputAction> J2Acelerar;
	UPROPERTY() TObjectPtr<UInputAction> J2Frenar;
	UPROPERTY() TObjectPtr<UInputAction> J2Direccion;
	UPROPERTY() TObjectPtr<UInputAction> J2FrenoMano;
	UPROPERTY() TObjectPtr<UInputAction> J2Reiniciar;
	UPROPERTY() TObjectPtr<UInputAction> J2Camara;
	UPROPERTY() TObjectPtr<UInputAction> J2DRS;
	UPROPERTY() TObjectPtr<UInputAction> J2Blando;
	UPROPERTY() TObjectPtr<UInputAction> J2Medio;
	UPROPERTY() TObjectPtr<UInputAction> J2Duro;
	UPROPERTY() TObjectPtr<UInputAction> J2Subir;
	UPROPERTY() TObjectPtr<UInputAction> J2Bajar;
	class ACarreraVehiculo* CocheJ2() const;
	void J2Acel(const FInputActionValue& V);
	void J2Freno(const FInputActionValue& V);
	void J2Dir(const FInputActionValue& V);
	void J2ManoPulsado(const FInputActionValue& V);
	void J2ManoSoltado(const FInputActionValue& V);
	void J2Reinicio(const FInputActionValue& V);
	void J2Cam(const FInputActionValue& V);
	void J2PulsarDRS(const FInputActionValue& V);
	void J2PulsarBlando(const FInputActionValue& V);
	void J2PulsarMedio(const FInputActionValue& V);
	void J2PulsarDuro(const FInputActionValue& V);
	void J2PulsarSubir(const FInputActionValue& V);
	void J2PulsarBajar(const FInputActionValue& V);
	void CrearEntradaJ2();
};
