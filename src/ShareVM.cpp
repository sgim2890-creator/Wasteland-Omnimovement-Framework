#include "Share8.h"
#include "f4se/PluginAPI.h"
#include "f4se/GameReferences.h"
#include "f4se/PapyrusVM.h"
#include "f4se/PapyrusNativeFunctions.h"

namespace wof::share {
using S=StaticFunctionTag;
using I=SInt32;
using B=BSFixedString;
static I start(S*,I op,I slot,I cat){return begin(op,slot,cat);}
static bool meta(S*,I id,B n,B d,B a){return name(id,n.c_str(),d.c_str(),a.c_str());}
static bool send(S*,I id,B k,float v){return put(id,k.c_str(),v);}
static I stage(S*,I id){return prepare(id);}
static float receive(S*,I id,B k){return read(id,k.c_str());}
static bool verify(S*,I id,B k,float v){return check(id,k.c_str(),v);}
static B done(S*,I id,bool ok){return B(end(id,ok));}
static B slots(S*,I page){return B(list(page));}
static bool install(VirtualMachine* vm){
    if(!vm)return false;
    const char* s="WOFShare";
    vm->RegisterFunction(new NativeFunction3<S,I,I,I,I>("Begin",s,start,vm));
    vm->RegisterFunction(new NativeFunction4<S,bool,I,B,B,B>("Name",s,meta,vm));
    vm->RegisterFunction(new NativeFunction3<S,bool,I,B,float>("Put",s,send,vm));
    vm->RegisterFunction(new NativeFunction1<S,I,I>("Prepare",s,stage,vm));
    vm->RegisterFunction(new NativeFunction2<S,float,I,B>("Read",s,receive,vm));
    vm->RegisterFunction(new NativeFunction3<S,bool,I,B,float>("Check",s,verify,vm));
    vm->RegisterFunction(new NativeFunction2<S,B,I,bool>("End",s,done,vm));
    vm->RegisterFunction(new NativeFunction1<S,B,I>("ListSlots",s,slots,vm));
    // Pure transaction-local access, no engine calls or file I/O.
    vm->SetFunctionFlags(s,"Put",IFunction::kFunctionFlag_NoWait);
    vm->SetFunctionFlags(s,"Read",IFunction::kFunctionFlag_NoWait);
    vm->SetFunctionFlags(s,"Check",IFunction::kFunctionFlag_NoWait);
    return true;
}
bool bind(void* papyrus){
    auto p=static_cast<F4SEPapyrusInterface*>(papyrus);
    return p&&p->interfaceVersion>=2&&p->Register&&p->Register(install);
}
}
