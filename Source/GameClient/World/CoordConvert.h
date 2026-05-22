#pragma once

#include "CoreMinimal.h"

/**
 * Coordinate system conversion between server and UE5.
 *
 * Server convention:  X = east,    Z = north,   Y = up   (metres)
 * UE5 convention:     X = forward, Y = right,   Z = up   (centimetres)
 *
 * Mapping:  Server X → UE5 Y,   Server Z → UE5 X,   Server Y → UE5 Z
 *           (multiply by 100 for metres → centimetres)
 */
namespace CoordConvert
{
    // Server-space position (metres) → UE5 world position (centimetres)
    FORCEINLINE FVector ToUE(float ServerX, float ServerY, float ServerZ)
    {
        return FVector(ServerZ * 100.f, ServerX * 100.f, ServerY * 100.f);
    }

    FORCEINLINE FVector ToUE(FVector Server)
    {
        return ToUE(Server.X, Server.Y, Server.Z);
    }

    // UE5 world position (centimetres) → server-space position (metres)
    FORCEINLINE FVector ToServer(FVector UE)
    {
        return FVector(UE.Y / 100.f, UE.Z / 100.f, UE.X / 100.f);
    }
}
