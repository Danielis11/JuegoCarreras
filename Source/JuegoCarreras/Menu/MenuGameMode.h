#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "MenuGameMode.generated.h"

class UMenuPrincipalWidget;

/** Modo del mapa MenuPrincipal: sin coche que conducir, solo camara y menu. */
UCLASS()
class JUEGOCARRERAS_API AMenuGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AMenuGameMode();

	virtual void RestartPlayer(AController* NewPlayer) override {}
};

/** Pone la camara del menu, muestra el raton y crea el menu principal. */
UCLASS()
class JUEGOCARRERAS_API AMenuPlayerController : public APlayerController
{
	GENERATED_BODY()

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UMenuPrincipalWidget> Menu;
};
