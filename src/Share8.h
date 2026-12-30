#pragma once
namespace wof::share {
bool bind(void* papyrus);
void setup(const wchar_t* plugin,const wchar_t* user,const wchar_t* documents=nullptr);
bool busy() noexcept;
void reset() noexcept;
bool pendingApply() noexcept;
void acceptProfile() noexcept;
int begin(int op,int slot,int category) noexcept;
bool name(int tx,const char* title,const char* desc,const char* author) noexcept;
bool put(int tx,const char* key,float value) noexcept;
int prepare(int tx) noexcept;
float read(int tx,const char* key) noexcept;
bool check(int tx,const char* key,float value) noexcept;
const char* end(int tx,bool ok) noexcept;
const char* list(int page) noexcept;
}
