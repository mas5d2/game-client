#include "GameNetworkManager.h"
#include "Proto/ProtobufIncludes.h"

#include "Sockets.h"
#include "SocketSubsystem.h"
#include "IPAddress.h"

DEFINE_LOG_CATEGORY_STATIC(LogGameNetwork, Log, All);

FGameNetworkManager::FGameNetworkManager()
{
}

FGameNetworkManager::~FGameNetworkManager()
{
    Disconnect();
}

bool FGameNetworkManager::Connect(const FString& Host, int32 Port)
{
    ISocketSubsystem* SocketSS = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
    if (!SocketSS)
    {
        UE_LOG(LogGameNetwork, Error, TEXT("Failed to get socket subsystem"));
        return false;
    }

    Socket = SocketSS->CreateSocket(NAME_Stream, TEXT("GameClientSocket"), false);
    if (!Socket)
    {
        UE_LOG(LogGameNetwork, Error, TEXT("Failed to create socket"));
        return false;
    }

    Socket->SetNonBlocking(false);
    Socket->SetNoDelay(true);

    TSharedRef<FInternetAddr> Addr = SocketSS->CreateInternetAddr();
    bool bIsValid = false;
    Addr->SetIp(*Host, bIsValid);
    if (!bIsValid)
    {
        UE_LOG(LogGameNetwork, Error, TEXT("Invalid host: %s"), *Host);
        return false;
    }
    Addr->SetPort(Port);

    if (!Socket->Connect(*Addr))
    {
        UE_LOG(LogGameNetwork, Error, TEXT("Failed to connect to %s:%d"), *Host, Port);
        SocketSS->DestroySocket(Socket);
        Socket = nullptr;
        return false;
    }

    bConnected = true;
    bStopRequested = false;

    ReaderThread = FRunnableThread::Create(this, TEXT("GameNetworkReader"),
        0, TPri_Normal);

    UE_LOG(LogGameNetwork, Log, TEXT("Connected to %s:%d"), *Host, Port);
    return true;
}

void FGameNetworkManager::Disconnect()
{
    bStopRequested = true;
    bConnected = false;

    if (Socket)
    {
        Socket->Close();
        ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
        Socket = nullptr;
    }

    if (ReaderThread)
    {
        ReaderThread->WaitForCompletion();
        delete ReaderThread;
        ReaderThread = nullptr;
    }
}

bool FGameNetworkManager::Send(const game::Envelope& Envelope)
{
    if (!bConnected || !Socket)
    {
        return false;
    }

    // Serialize
    std::string Serialized;
    if (!Envelope.SerializeToString(&Serialized))
    {
        UE_LOG(LogGameNetwork, Warning, TEXT("Failed to serialize envelope"));
        return false;
    }

    // Length prefix — 4 bytes big-endian
    uint32 MsgLen = static_cast<uint32>(Serialized.size());
    uint8 LenBuf[4];
    LenBuf[0] = (MsgLen >> 24) & 0xFF;
    LenBuf[1] = (MsgLen >> 16) & 0xFF;
    LenBuf[2] = (MsgLen >>  8) & 0xFF;
    LenBuf[3] = (MsgLen      ) & 0xFF;

    int32 Sent = 0;
    if (!Socket->Send(LenBuf, 4, Sent) || Sent != 4)
    {
        UE_LOG(LogGameNetwork, Warning, TEXT("Failed to send length prefix"));
        return false;
    }

    if (!Socket->Send(
            reinterpret_cast<const uint8*>(Serialized.data()),
            static_cast<int32>(Serialized.size()),
            Sent)
        || Sent != static_cast<int32>(Serialized.size()))
    {
        UE_LOG(LogGameNetwork, Warning, TEXT("Failed to send message body"));
        return false;
    }

    return true;
}

bool FGameNetworkManager::ReadExact(uint8* Buffer, int32 NumBytes)
{
    int32 TotalRead = 0;
    while (TotalRead < NumBytes && !bStopRequested)
    {
        int32 Read = 0;
        if (!Socket->Recv(Buffer + TotalRead, NumBytes - TotalRead, Read)
            || Read <= 0)
        {
            return false;
        }
        TotalRead += Read;
    }
    return TotalRead == NumBytes;
}

uint32 FGameNetworkManager::Run()
{
    UE_LOG(LogGameNetwork, Log, TEXT("Reader thread started"));

    while (!bStopRequested && bConnected)
    {
        // Read 4-byte length prefix
        uint8 LenBuf[4];
        if (!ReadExact(LenBuf, 4))
        {
            break;
        }

        uint32 MsgLen = ((uint32)LenBuf[0] << 24)
                      | ((uint32)LenBuf[1] << 16)
                      | ((uint32)LenBuf[2] <<  8)
                      | ((uint32)LenBuf[3]);

        if (MsgLen == 0 || MsgLen > 1024 * 1024) // sanity: max 1MB
        {
            UE_LOG(LogGameNetwork, Warning, TEXT("Invalid message length: %u"), MsgLen);
            break;
        }

        // Read message body
        TArray<uint8> Body;
        Body.SetNumUninitialized(MsgLen);
        if (!ReadExact(Body.GetData(), MsgLen))
        {
            break;
        }

        // Enqueue raw bytes — dispatch on game thread
        IncomingQueue.Enqueue(MoveTemp(Body));
    }

    bConnected = false;
    UE_LOG(LogGameNetwork, Log, TEXT("Reader thread stopped"));
    return 0;
}

void FGameNetworkManager::Stop()
{
    bStopRequested = true;
}

void FGameNetworkManager::DispatchPendingMessages()
{
    TArray<uint8> Body;
    while (IncomingQueue.Dequeue(Body))
    {
        game::Envelope Envelope;
        if (Envelope.ParseFromArray(Body.GetData(), Body.Num()))
        {
            OnEnvelopeReceived.Broadcast(Envelope);
        }
        else
        {
            UE_LOG(LogGameNetwork, Warning, TEXT("Failed to parse envelope"));
        }
    }
}
