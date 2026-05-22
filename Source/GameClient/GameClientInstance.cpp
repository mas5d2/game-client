#include "GameClientInstance.h"
#include "Network/Proto/ProtobufIncludes.h"
#include "Player/ServerDrivenPawn.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"

DEFINE_LOG_CATEGORY_STATIC(LogGameClient, Log, All);

void UGameClientInstance::Init()
{
    Super::Init();

    NetworkManager = MakeUnique<FGameNetworkManager>();
    NetworkManager->OnEnvelopeReceived.AddUObject(this, &UGameClientInstance::OnEnvelopeReceived);

    // Read config directly from DefaultGame.ini — reliable in both PIE and standalone.
    // UPROPERTY(Config) has timing issues in PIE; direct file read always works.
    static const TCHAR* Section = TEXT("/Script/GameClient.GameClientInstance");
    FString IniPath = FPaths::ProjectConfigDir() / TEXT("DefaultGame.ini");

    FString Val;
    if (GConfig->GetString(Section, TEXT("GatewayHost"), Val, IniPath)) GatewayHost = Val;
    if (GConfig->GetString(Section, TEXT("DevToken"),    Val, IniPath)) DevToken    = Val;

    int32 PortVal = 0;
    if (GConfig->GetInt(Section, TEXT("GatewayPort"), PortVal, IniPath)) GatewayPort = PortVal;

    // Command line overrides: -GatewayHost=x -GatewayPort=7001 -DevToken=...
    FString CmdHost, CmdToken;
    int32   CmdPort = 0;
    if (FParse::Value(FCommandLine::Get(), TEXT("GatewayHost="), CmdHost))  GatewayHost = CmdHost;
    if (FParse::Value(FCommandLine::Get(), TEXT("GatewayPort="), CmdPort))  GatewayPort = CmdPort;
    if (FParse::Value(FCommandLine::Get(), TEXT("DevToken="),    CmdToken)) DevToken    = CmdToken;

    UE_LOG(LogGameClient, Log, TEXT("GameClientInstance init — gateway %s:%d  token=%s"),
        *GatewayHost, GatewayPort,
        DevToken.IsEmpty() ? TEXT("(none)") : TEXT("set"));

    if (!ConnectToGateway(GatewayHost, GatewayPort))
    {
        UE_LOG(LogGameClient, Error, TEXT("Failed to connect to gateway. Is the server running?"));
    }
}

void UGameClientInstance::Shutdown()
{
    if (NetworkManager)
    {
        NetworkManager->Disconnect();
        NetworkManager.Reset();
    }
    Super::Shutdown();
}

void UGameClientInstance::Tick(float DeltaTime)
{
    if (NetworkManager)
    {
        NetworkManager->DispatchPendingMessages();
    }
}

bool UGameClientInstance::ConnectToGateway(const FString& Host, int32 Port)
{
    if (!NetworkManager) return false;
    UE_LOG(LogGameClient, Log, TEXT("Connecting to gateway %s:%d"), *Host, Port);
    return NetworkManager->Connect(Host, Port);
}

void UGameClientInstance::Login(const FString& Token, const FString& ServerId)
{
    if (!NetworkManager) return;
    StoredToken = Token;

    std::string TokenStr(TCHAR_TO_UTF8(*Token));
    std::string ServerStr(TCHAR_TO_UTF8(*ServerId));

    game::Envelope Env;
    Env.set_seq(1);
    auto* Req = Env.mutable_login_request();
    Req->set_token(TokenStr);
    Req->set_server_id(ServerStr);
    NetworkManager->Send(Env);
}

void UGameClientInstance::SelectCharacter(const FString& CharacterId)
{
    if (!NetworkManager) return;

    std::string CharStr(TCHAR_TO_UTF8(*CharacterId));

    game::Envelope Env;
    Env.set_seq(2);
    auto* Req = Env.mutable_character_select();
    Req->set_character_id(CharStr);
    NetworkManager->Send(Env);
}

bool UGameClientInstance::IsConnected() const
{
    return NetworkManager && NetworkManager->IsConnected();
}

void UGameClientInstance::OnEnvelopeReceived(const game::Envelope& Envelope)
{
    using Payload = game::Envelope::PayloadCase;

    switch (Envelope.payload_case())
    {
        case Payload::kServerList:
        {
            const auto& List = Envelope.server_list();
            UE_LOG(LogGameClient, Log, TEXT("ServerList: %d servers"), List.servers_size());

            if (List.servers_size() == 0) break;

            const auto& First = List.servers(0);
            StoredServerId = UTF8_TO_TCHAR(First.server_id().c_str());
            UE_LOG(LogGameClient, Log, TEXT("Selected server: %s (%s)"),
                *StoredServerId, UTF8_TO_TCHAR(First.name().c_str()));

            if (!DevToken.IsEmpty())
            {
                UE_LOG(LogGameClient, Log, TEXT("Auto-login with DevToken"));
                Login(DevToken, StoredServerId);
            }
            else
            {
                UE_LOG(LogGameClient, Warning, TEXT("No DevToken in DefaultGame.ini [/Script/GameClient.GameClientInstance]"));
            }
            break;
        }

        case Payload::kLoginResponse:
        {
            const auto& R = Envelope.login_response();
            if (R.ok())
            {
                StoredSessionId = UTF8_TO_TCHAR(R.session_id().c_str());
                UE_LOG(LogGameClient, Log, TEXT("Login OK — session: %s"), *StoredSessionId);
            }
            else
            {
                UE_LOG(LogGameClient, Error, TEXT("Login failed: %s"),
                    UTF8_TO_TCHAR(R.error().c_str()));
            }
            break;
        }

        case Payload::kCharacterList:
        {
            const auto& List = Envelope.character_list();
            UE_LOG(LogGameClient, Log, TEXT("CharacterList: %d characters"), List.characters_size());

            PendingCharacterList.Reset();
            for (int i = 0; i < List.characters_size(); ++i)
            {
                const auto& C = List.characters(i);
                FString Id = UTF8_TO_TCHAR(C.id().c_str());
                UE_LOG(LogGameClient, Log, TEXT("  [%s] %s — %s lv%d"),
                    *Id,
                    UTF8_TO_TCHAR(C.name().c_str()),
                    UTF8_TO_TCHAR(C.class_().c_str()),
                    C.level());
                PendingCharacterList.Add(Id);
            }

            if (PendingCharacterList.Num() > 0)
            {
                UE_LOG(LogGameClient, Log, TEXT("Auto-selecting first character"));
                SelectCharacter(PendingCharacterList[0]);
            }
            break;
        }

        case Payload::kSessionReady:
        {
            const auto& S = Envelope.session_ready();
            LocalEntityId = UTF8_TO_TCHAR(S.entity_id().c_str());
            const auto& P = S.position();
            FVector SpawnPos(P.x(), P.y(), P.z());

            UE_LOG(LogGameClient, Log, TEXT("=== SESSION READY === entity=%s zone=%s spawn=(%s)"),
                *LocalEntityId,
                UTF8_TO_TCHAR(S.zone_id().c_str()),
                *SpawnPos.ToString());

            // Tell subsystem which entity is local so it won't spawn an actor for us
            if (auto* ES = GetSubsystem<UEntitySubsystem>())
            {
                ES->SetLocalEntityId(LocalEntityId);
            }

            // Tell the pawn where to start
            if (AServerDrivenPawn* Pawn = Cast<AServerDrivenPawn>(
                    GetWorld()->GetFirstPlayerController()->GetPawn()))
            {
                Pawn->OnSessionReady(LocalEntityId, SpawnPos);
            }
            break;
        }

        case Payload::kZoneSnapshot:
        {
            const auto& Snap = Envelope.zone_snapshot();
            UE_LOG(LogGameClient, Log, TEXT("ZoneSnapshot: %d entities"), Snap.entities_size());
            if (auto* ES = GetSubsystem<UEntitySubsystem>())
            {
                ES->HandleSnapshot(Snap);
            }
            break;
        }

        case Payload::kEntityUpdate:
        {
            const auto& U  = Envelope.entity_update();
            FString EId    = UTF8_TO_TCHAR(U.entity_id().c_str());
            const auto& P  = U.position();

            if (EId == LocalEntityId)
            {
                // Server-authoritative position for local player → update pawn
                if (AServerDrivenPawn* Pawn = Cast<AServerDrivenPawn>(
                        GetWorld()->GetFirstPlayerController()->GetPawn()))
                {
                    Pawn->ApplyServerPosition(FVector(P.x(), P.y(), P.z()), U.yaw());
                }
            }
            else if (auto* ES = GetSubsystem<UEntitySubsystem>())
            {
                ES->HandleUpdate(U);
            }
            break;
        }

        case Payload::kEntityRemove:
        {
            UE_LOG(LogGameClient, Log, TEXT("EntityRemove: %s"),
                UTF8_TO_TCHAR(Envelope.entity_remove().entity_id().c_str()));
            if (auto* ES = GetSubsystem<UEntitySubsystem>())
            {
                ES->HandleRemove(Envelope.entity_remove());
            }
            break;
        }

        default:
            break;
    }
}
