#include "Carrera/CarreraPlayerController.h"
#include "Core/CarreraGameInstance.h"
#include "UI/HUDCarreraWidget.h"

#include "Blueprint/UserWidget.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Kismet/GameplayStatics.h"
#include "InputModifiers.h"
#include "Vehiculos/CarreraVehiculo.h"

ACarreraPlayerController::ACarreraPlayerController()
{
	ClaseHUD = UHUDCarreraWidget::StaticClass();
}

void ACarreraPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	AccionPausa = NewObject<UInputAction>(this, TEXT("IA_Pausa"));
	AccionPausa->ValueType = EInputActionValueType::Boolean;
	AccionPausa->bTriggerWhenPaused = true;

	ContextoUI = NewObject<UInputMappingContext>(this, TEXT("IMC_Carrera_UI"));
	ContextoUI->MapKey(AccionPausa, EKeys::P);
	ContextoUI->MapKey(AccionPausa, EKeys::Escape);
	ContextoUI->MapKey(AccionPausa, EKeys::Gamepad_Special_Right);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		EIC->BindAction(AccionPausa, ETriggerEvent::Started, this, &ACarreraPlayerController::AlternarPausa);
	}

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->AddMappingContext(ContextoUI, 10);
	}

	CrearEntradaJ2();
}

ACarreraVehiculo* ACarreraPlayerController::CocheJ2() const
{
	return Cast<ACarreraVehiculo>(UGameplayStatics::GetPlayerPawn(this, 1));
}

void ACarreraPlayerController::CrearEntradaJ2()
{
	const UCarreraGameInstance* GI = GetGameInstance<UCarreraGameInstance>();
	if (!GI || GI->GetNumeroJugadores() < 2 || !GetLocalPlayer() || GetLocalPlayer()->GetLocalPlayerIndex() != 0)
	{
		return;
	}
	auto Crear = [this](const TCHAR* Nombre, EInputActionValueType Tipo)
	{
		UInputAction* A = NewObject<UInputAction>(this, Nombre);
		A->ValueType = Tipo;
		return A;
	};
	J2Acelerar = Crear(TEXT("IA_J2_Acelerar"), EInputActionValueType::Axis1D);
	J2Frenar = Crear(TEXT("IA_J2_Frenar"), EInputActionValueType::Axis1D);
	J2Direccion = Crear(TEXT("IA_J2_Direccion"), EInputActionValueType::Axis1D);
	J2FrenoMano = Crear(TEXT("IA_J2_FrenoMano"), EInputActionValueType::Boolean);
	J2Reiniciar = Crear(TEXT("IA_J2_Reiniciar"), EInputActionValueType::Boolean);
	J2Camara = Crear(TEXT("IA_J2_Camara"), EInputActionValueType::Boolean);
	J2DRS = Crear(TEXT("IA_J2_DRS"), EInputActionValueType::Boolean);
	J2Blando = Crear(TEXT("IA_J2_Blando"), EInputActionValueType::Boolean);
	J2Medio = Crear(TEXT("IA_J2_Medio"), EInputActionValueType::Boolean);
	J2Duro = Crear(TEXT("IA_J2_Duro"), EInputActionValueType::Boolean);
	J2Subir = Crear(TEXT("IA_J2_Subir"), EInputActionValueType::Boolean);
	J2Bajar = Crear(TEXT("IA_J2_Bajar"), EInputActionValueType::Boolean);

	ContextoJ2 = NewObject<UInputMappingContext>(this, TEXT("IMC_J2_Teclado"));
	ContextoJ2->MapKey(J2Acelerar, EKeys::Up);
	ContextoJ2->MapKey(J2Frenar, EKeys::Down);
	ContextoJ2->MapKey(J2Direccion, EKeys::Right);
	ContextoJ2->MapKey(J2Direccion, EKeys::Left).Modifiers.Add(NewObject<UInputModifierNegate>(ContextoJ2));
	ContextoJ2->MapKey(J2FrenoMano, EKeys::RightControl);
	ContextoJ2->MapKey(J2FrenoMano, EKeys::NumPadZero);
	ContextoJ2->MapKey(J2Reiniciar, EKeys::RightShift);
	ContextoJ2->MapKey(J2Camara, EKeys::End);
	ContextoJ2->MapKey(J2DRS, EKeys::Enter);
	ContextoJ2->MapKey(J2Blando, EKeys::Eight);
	ContextoJ2->MapKey(J2Medio, EKeys::Nine);
	ContextoJ2->MapKey(J2Duro, EKeys::Zero);
	ContextoJ2->MapKey(J2Subir, EKeys::PageUp);
	ContextoJ2->MapKey(J2Subir, EKeys::Add);
	ContextoJ2->MapKey(J2Bajar, EKeys::PageDown);
	ContextoJ2->MapKey(J2Bajar, EKeys::Subtract);

	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		for (const ETriggerEvent Ev : { ETriggerEvent::Triggered, ETriggerEvent::Completed })
		{
			EIC->BindAction(J2Acelerar, Ev, this, &ACarreraPlayerController::J2Acel);
			EIC->BindAction(J2Frenar, Ev, this, &ACarreraPlayerController::J2Freno);
			EIC->BindAction(J2Direccion, Ev, this, &ACarreraPlayerController::J2Dir);
		}
		EIC->BindAction(J2FrenoMano, ETriggerEvent::Started, this, &ACarreraPlayerController::J2ManoPulsado);
		EIC->BindAction(J2FrenoMano, ETriggerEvent::Completed, this, &ACarreraPlayerController::J2ManoSoltado);
		EIC->BindAction(J2Reiniciar, ETriggerEvent::Started, this, &ACarreraPlayerController::J2Reinicio);
		EIC->BindAction(J2Camara, ETriggerEvent::Started, this, &ACarreraPlayerController::J2Cam);
		EIC->BindAction(J2DRS, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarDRS);
		EIC->BindAction(J2Blando, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarBlando);
		EIC->BindAction(J2Medio, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarMedio);
		EIC->BindAction(J2Duro, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarDuro);
		EIC->BindAction(J2Subir, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarSubir);
		EIC->BindAction(J2Bajar, ETriggerEvent::Started, this, &ACarreraPlayerController::J2PulsarBajar);
	}
	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Sub->AddMappingContext(ContextoJ2, 5);
	}
}

void ACarreraPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		if (ContextoUI)
		{
			Sub->AddMappingContext(ContextoUI, 10);
		}
	}

	MostrarCursor(false);

	CrearHUD();
}

void ACarreraPlayerController::ReceivedPlayer()
{
	Super::ReceivedPlayer();
	MostrarCursor(false);
	CrearHUD();
}

void ACarreraPlayerController::CrearHUD()
{
	if (HUD || !ClaseHUD || !GetLocalPlayer())
	{
		return;
	}
	HUD = CreateWidget<UUserWidget>(this, ClaseHUD);
	if (HUD)
	{
		// En pantalla dividida cada jugador ve su HUD en su mitad
		HUD->AddToPlayerScreen();
	}
}

bool ACarreraPlayerController::EstaEnPausa() const
{
	return IsPaused();
}

void ACarreraPlayerController::AlternarPausa()
{
	const bool bPausar = !IsPaused();
	SetPause(bPausar);
	MostrarCursor(bPausar);
}

void ACarreraPlayerController::MostrarCursor(bool bMostrar)
{
	SetShowMouseCursor(bMostrar);
	if (bMostrar)
	{
		FInputModeGameAndUI Modo;
		Modo.SetHideCursorDuringCapture(false);
		SetInputMode(Modo);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

void ACarreraPlayerController::ReiniciarCarrera()
{
	SetPause(false);
	if (UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		GI->ReiniciarCarrera();
	}
	else
	{
		UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this, true)));
	}
}

void ACarreraPlayerController::IrAlMenu()
{
	SetPause(false);
	if (UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		GI->IrAlMenu();
	}
}

void ACarreraPlayerController::J2Acel(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaAcelerar(V.Get<float>()); } }
void ACarreraPlayerController::J2Freno(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaFrenar(V.Get<float>()); } }
void ACarreraPlayerController::J2Dir(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaDireccion(V.Get<float>()); } }
void ACarreraPlayerController::J2ManoPulsado(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaFrenoMano(true); } }
void ACarreraPlayerController::J2ManoSoltado(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaFrenoMano(false); } }
void ACarreraPlayerController::J2Reinicio(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->VolverAlCheckpoint(); } }
void ACarreraPlayerController::J2Cam(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->CambiarCamara(); } }
void ACarreraPlayerController::J2PulsarDRS(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaDRS(); } }
void ACarreraPlayerController::J2PulsarBlando(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaNeumatico(0); } }
void ACarreraPlayerController::J2PulsarMedio(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaNeumatico(1); } }
void ACarreraPlayerController::J2PulsarDuro(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaNeumatico(2); } }
void ACarreraPlayerController::J2PulsarSubir(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaSubirMarcha(); } }
void ACarreraPlayerController::J2PulsarBajar(const FInputActionValue& V) { if (ACarreraVehiculo* C = CocheJ2()) { C->EntradaBajarMarcha(); } }
