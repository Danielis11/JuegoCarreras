#include "Menu/MenuGameMode.h"
#include "Menu/MenuPrincipalWidget.h"
#include "Core/CarreraGameInstance.h"

#include "Camera/CameraActor.h"
#include "EngineUtils.h"

AMenuGameMode::AMenuGameMode()
{
	DefaultPawnClass = nullptr;
	PlayerControllerClass = AMenuPlayerController::StaticClass();
}

void AMenuPlayerController::BeginPlay()
{
	Super::BeginPlay();

	if (!IsLocalController())
	{
		return;
	}

	// Al volver al menu, la proxima carrera vuelve a usar la seleccion del menu
	if (UCarreraGameInstance* GI = Cast<UCarreraGameInstance>(GetGameInstance()))
	{
		GI->bVieneDelMenu = false;
	}

	for (TActorIterator<ACameraActor> It(GetWorld()); It; ++It)
	{
		SetViewTarget(*It);
		break;
	}

	Menu = CreateWidget<UMenuPrincipalWidget>(this, UMenuPrincipalWidget::StaticClass());
	if (Menu)
	{
		Menu->AddToViewport();
		FInputModeUIOnly Modo;
		Modo.SetWidgetToFocus(Menu->TakeWidget());
		Modo.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Modo);
	}
	SetShowMouseCursor(true);
}
