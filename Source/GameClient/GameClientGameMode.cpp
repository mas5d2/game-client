#include "GameClientGameMode.h"
#include "Player/ServerDrivenPawn.h"

AGameClientGameMode::AGameClientGameMode()
{
    DefaultPawnClass = AServerDrivenPawn::StaticClass();
}
