#include "GameClientInstance.h"
#include "Network/Proto/ProtobufIncludes.h"

DEFINE_LOG_CATEGORY_STATIC(LogGameClient, Log, All);

void UGameClientInstance::Init()
{
    Super::Init();
    NetworkManager = MakeUnique<FGameNetworkManager>();
    NetworkManager->OnEnvelopeReceived.AddUObject(this, &UGameClientInstance::OnEnvelopeReceived);
    UE_LOG(LogGameClient, Log, TEXT("GameClientInstance initialized"));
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

bool UGameClientInstance::ConnectToGateway(const FString& Host, int32 Port)
{
    if (!NetworkManager)
    {
        return false;
    }
    UE_LOG(LogGameClient, Log, TEXT("Connecting to gateway %s:%d"), *Host, Port);
    return NetworkManager->Connect(Host, Port);
}

void UGameClientInstance::Tick(float DeltaTime)
{
    if (NetworkManager)
    {
        NetworkManager->DispatchPendingMessages();
    }
}

void UGameClientInstance::Login(const FString& Token, const FString& ServerId)
{
    if (!NetworkManager) return;

    StoredToken = Token;

    // Use std::string explicitly to avoid string_view ABI mismatch with protobuf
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
            UE_LOG(LogGameClient, Log, TEXT("Received ServerList: %d servers"), List.servers_size());
            for (int i = 0; i < List.servers_size(); ++i)
            {
                const auto& S = List.servers(i);
                UE_LOG(LogGameClient, Log, TEXT("  [%s] %s (%s) — %d/%d — %s"),
                    UTF8_TO_TCHAR(S.server_id().c_str()),
                    UTF8_TO_TCHAR(S.name().c_str()),
                    UTF8_TO_TCHAR(S.region().c_str()),
                    S.player_count(), S.max_players(),
                    UTF8_TO_TCHAR(S.status().c_str()));
            }
            break;
        }

        case Payload::kLoginResponse:
        {
            const auto& R = Envelope.login_response();
            if (R.ok())
            {
                UE_LOG(LogGameClient, Log, TEXT("Login OK — session: %s"),
                    UTF8_TO_TCHAR(R.session_id().c_str()));
            }
            else
            {
                UE_LOG(LogGameClient, Warning, TEXT("Login failed: %s"),
                    UTF8_TO_TCHAR(R.error().c_str()));
            }
            break;
        }

        case Payload::kSessionReady:
        {
            const auto& S = Envelope.session_ready();
            UE_LOG(LogGameClient, Log, TEXT("Session ready — entity: %s zone: %s"),
                UTF8_TO_TCHAR(S.entity_id().c_str()),
                UTF8_TO_TCHAR(S.zone_id().c_str()));
            break;
        }

        case Payload::kEntityUpdate:
        {
            const auto& U = Envelope.entity_update();
            // High frequency — no log. World subsystem will handle this.
            break;
        }

        case Payload::kEntityRemove:
        {
            UE_LOG(LogGameClient, Log, TEXT("Entity removed: %s"),
                UTF8_TO_TCHAR(Envelope.entity_remove().entity_id().c_str()));
            break;
        }

        case Payload::kZoneSnapshot:
        {
            const auto& Snap = Envelope.zone_snapshot();
            UE_LOG(LogGameClient, Log, TEXT("Zone snapshot: %d entities"), Snap.entities_size());
            break;
        }

        case Payload::kCharacterList:
        {
            const auto& List = Envelope.character_list();
            UE_LOG(LogGameClient, Log, TEXT("Character list: %d characters"), List.characters_size());
            for (int i = 0; i < List.characters_size(); ++i)
            {
                const auto& C = List.characters(i);
                UE_LOG(LogGameClient, Log, TEXT("  [%s] %s — %s lv%d"),
                    UTF8_TO_TCHAR(C.id().c_str()),
                    UTF8_TO_TCHAR(C.name().c_str()),
                    UTF8_TO_TCHAR(C.class_().c_str()),
                    C.level());
            }
            // Store for later use (character selection UI)
            PendingCharacterList.Reset();
            for (int i = 0; i < List.characters_size(); ++i)
            {
                const auto& C = List.characters(i);
                PendingCharacterList.Add(FString(UTF8_TO_TCHAR(C.id().c_str())));
            }
            break;
        }

        default:
            break;
    }
}
