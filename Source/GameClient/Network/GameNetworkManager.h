#pragma once

#include "CoreMinimal.h"
#include "Sockets.h"
#include "SocketSubsystem.h"
#include "HAL/Runnable.h"
#include "HAL/RunnableThread.h"
#include "Containers/CircularQueue.h"

// Forward declare proto types to avoid including heavy headers everywhere
namespace game { class Envelope; }

DECLARE_MULTICAST_DELEGATE_OneParam(FOnEnvelopeReceived, const game::Envelope&);

/**
 * Manages the persistent TCP connection to the gateway.
 * Runs a background thread for reading. Sends are called from game thread.
 * Framing: 4-byte big-endian length prefix + protobuf payload.
 */
class GAMECLIENT_API FGameNetworkManager : public FRunnable
{
public:
    FGameNetworkManager();
    ~FGameNetworkManager();

    // Connect to gateway. Call once on startup.
    bool Connect(const FString& Host, int32 Port);

    // Disconnect cleanly.
    void Disconnect();

    bool IsConnected() const { return bConnected; }

    // Send an envelope. Thread-safe, can be called from game thread.
    bool Send(const game::Envelope& Envelope);

    // Delegate — fired on game thread when a message arrives.
    FOnEnvelopeReceived OnEnvelopeReceived;

    // Call this from game thread (e.g. Tick) to dispatch received messages.
    void DispatchPendingMessages();

private:
    // FRunnable interface — runs on background reader thread
    virtual uint32 Run() override;
    virtual void Stop() override;

    bool ReadExact(uint8* Buffer, int32 NumBytes);

    FSocket*         Socket      = nullptr;
    FRunnableThread* ReaderThread = nullptr;
    std::atomic<bool> bConnected { false };
    std::atomic<bool> bStopRequested { false };

    // Queue of serialized envelopes received on reader thread,
    // dispatched to game thread in DispatchPendingMessages.
    TQueue<TArray<uint8>, EQueueMode::Mpsc> IncomingQueue;
};
