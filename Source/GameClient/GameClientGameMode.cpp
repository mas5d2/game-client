#include "GameClientGameMode.h"
#include "Player/ServerDrivenPawn.h"
#include "Player/GameClientPlayerController.h"

AGameClientGameMode::AGameClientGameMode()
{
    DefaultPawnClass      = AServerDrivenPawn::StaticClass();
    PlayerControllerClass = AGameClientPlayerController::StaticClass();
}
