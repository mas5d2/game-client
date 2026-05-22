#include "CoreMinimal.h"

THIRD_PARTY_INCLUDES_START

#pragma clang diagnostic ignored "-Wundef"
#pragma clang diagnostic ignored "-Wdeprecated-builtins"
#pragma clang diagnostic ignored "-Wshadow"
#pragma clang diagnostic ignored "-Weverything"

#pragma push_macro("verify")
#pragma push_macro("check")
#pragma push_macro("ensure")
#pragma push_macro("TEXT")
#pragma push_macro("PI")
#pragma push_macro("MIN")
#pragma push_macro("MAX")
#pragma push_macro("IN")
#pragma push_macro("OUT")

#undef verify
#undef check
#undef ensure
#undef TEXT
#undef PI
#undef MIN
#undef MAX
#undef IN
#undef OUT

#include "messages.pb.cc.nounity"

#pragma pop_macro("verify")
#pragma pop_macro("check")
#pragma pop_macro("ensure")
#pragma pop_macro("TEXT")
#pragma pop_macro("PI")
#pragma pop_macro("MIN")
#pragma pop_macro("MAX")
#pragma pop_macro("IN")
#pragma pop_macro("OUT")

THIRD_PARTY_INCLUDES_END
