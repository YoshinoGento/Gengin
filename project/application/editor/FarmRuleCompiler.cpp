#include "editor/FarmRuleCompiler.h"
#include <windows.h>
#include <atomic>
#include <cstring>
#include <fstream>
#include <optional>
#include <vector>

namespace editor::rulelab {
namespace fs=std::filesystem;
namespace {
struct Handle {
    HANDLE h=nullptr;
    ~Handle(){if(h && h!=INVALID_HANDLE_VALUE)CloseHandle(h);}
    Handle()=default;
    Handle(const Handle&)=delete;
    Handle& operator=(const Handle&)=delete;
};
std::optional<std::string> Read(const fs::path& path,size_t limit,bool truncate=false){
    std::error_code ec;auto size=fs::file_size(path,ec);
    if(ec || (!truncate && size>limit))return {};
    std::string data(static_cast<size_t>((std::min)(size,std::uintmax_t(limit))),'\0');
    std::ifstream in(path,std::ios::binary);
    if(!in.read(data.data(),static_cast<std::streamsize>(data.size())))return {};
    return data;
}
bool Put(const fs::path& path,const std::string& data){
    std::ofstream out(path,std::ios::binary|std::ios::trunc);out<<data;out.close();return out.good();
}
std::string Diagnostics(const fs::path& log){
    auto text=Read(log,8192,true).value_or("");
    if(text.empty())return "コンパイルに失敗しました。";
    const int size=static_cast<int>(text.size());
    if(MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text.data(),size,nullptr,0)>0)return text;
    const int units=MultiByteToWideChar(CP_ACP,0,text.data(),size,nullptr,0);
    if(!units)return "コンパイラのメッセージを読めません。";
    std::wstring wide(units,L'\0');
    MultiByteToWideChar(CP_ACP,0,text.data(),size,wide.data(),units);
    const int bytes=WideCharToMultiByte(CP_UTF8,0,wide.data(),units,nullptr,0,nullptr,nullptr);
    std::string utf8(bytes,'\0');
    WideCharToMultiByte(CP_UTF8,0,wide.data(),units,utf8.data(),bytes,nullptr,nullptr);
    return utf8;
}
struct Scratch {
    fs::path dir;
    ~Scratch(){
        std::error_code ec;
        for(const auto* name:{"samples.inl","draft.inl","preview.obj","build.log"})fs::remove(dir/name,ec);
        fs::remove(dir,ec);
    }
};
bool Decode(const fs::path& path,std::span<unsigned char> marks){
    const auto data=Read(path,4*1024*1024);
    if(!data || data->size()<sizeof(IMAGE_FILE_HEADER))return false;
    IMAGE_FILE_HEADER head{};std::memcpy(&head,data->data(),sizeof(head));
    size_t offset=sizeof(head)+head.SizeOfOptionalHeader;
    if(head.Machine!=IMAGE_FILE_MACHINE_AMD64 || offset>data->size() ||
       head.NumberOfSections>(data->size()-offset)/sizeof(IMAGE_SECTION_HEADER))return false;
    for(unsigned n=0;n<head.NumberOfSections;++n,offset+=sizeof(IMAGE_SECTION_HEADER)){
        IMAGE_SECTION_HEADER section{};std::memcpy(&section,data->data()+offset,sizeof(section));
        if(std::memcmp(section.Name,".marks\0\0",8)!=0)continue;
        const size_t pos=section.PointerToRawData;
        if(section.SizeOfRawData<marks.size() || pos>data->size() || section.SizeOfRawData>data->size()-pos)return false;
        std::memcpy(marks.data(),data->data()+pos,marks.size());
        return std::all_of(marks.begin(),marks.end(),[](auto v){return v<=1;});
    }
    return false;
}
}
fs::path RuleFile(const fs::path& root){return root/"project/application/farm/rules/PlayerGardenRule.inl";}
fs::path FindCheckout(){
    std::error_code ec;
    for(auto p=fs::current_path(ec);!ec && !p.empty();p=p.parent_path()){
        if(fs::is_regular_file(p/"tools/rule_lab/compile.cmd",ec) && fs::is_regular_file(RuleFile(p),ec))return p;
        ec.clear();if(p==p.root_path())break;
    }
    return {};
}
bool ReadCode(const fs::path& file,std::string& text){
    auto data=Read(file,maxCode);
    if(!data || data->find('\0')!=std::string::npos)return false;
    text=std::move(*data);return true;
}
bool WriteCode(const fs::path& file,const std::string& text){
    if(text.empty() || text.size()>maxCode || text.find('\0')!=std::string::npos)return false;
    std::error_code ec;fs::create_directories(file.parent_path(),ec);if(ec)return false;
    const fs::path tmp=file.wstring()+L".tmp."+std::to_wstring(GetCurrentProcessId());
    if(Put(tmp,text) && MoveFileExW(tmp.c_str(),file.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))return true;
    fs::remove(tmp,ec);return false;
}
Result Compile(const fs::path& root,const std::string& body,std::span<const farm::rules::Sample> cells){
    Result result;
    if(cells.empty() || cells.size()>result.marks.size()){result.message="入力マス数が範囲外です。";return result;}
    if(root.empty() || body.empty() || body.size()>maxCode){result.message="入力が空か、長すぎます。";return result;}
    const auto base=root/"generated/rule_lab";fs::create_directories(base);
    static std::atomic_uint serial{};
    const fs::path dir=base/(std::to_string(GetCurrentProcessId())+"-"+std::to_string(GetTickCount64())+"-"+std::to_string(++serial));
    if(!fs::create_directory(dir)){result.message="作業フォルダーを作れません。";return result;}
    Scratch scratch{dir};
    if(!Put(dir/"draft.inl",body)){result.message="試行用コードを書けません。";return result;}
    std::ofstream rows(dir/"samples.inl");
    const auto tile=[&](const farm::rules::Tile& t){rows<<"{"<<t.height<<","<<t.tree<<","<<t.deck<<"}";};
    for(const auto& s:cells){rows<<"{";tile(s.design);rows<<",";tile(s.game);rows<<"},\n";}
    rows.close();if(!rows){result.message="入力マスを書けません。";return result;}
    wchar_t sys[MAX_PATH]{};if(!GetSystemDirectoryW(sys,MAX_PATH)){result.message="cmd.exe が見つかりません。";return result;}
    const auto cmd=fs::path(sys)/"cmd.exe";
    // The helper path is fixed relative to the scratch directory. User text never enters the command line.
    std::wstring line=L"cmd.exe /d /c ..\\..\\..\\tools\\rule_lab\\compile.cmd >build.log 2>&1";
    Handle job;job.h=CreateJobObjectW(nullptr,nullptr);
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    STARTUPINFOW start{};start.cb=sizeof(start);PROCESS_INFORMATION pi{};
    if(!job.h || !SetInformationJobObject(job.h,JobObjectExtendedLimitInformation,&limits,sizeof(limits)) ||
       !CreateProcessW(cmd.c_str(),line.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED|CREATE_NO_WINDOW,
            nullptr,dir.c_str(),&start,&pi)){result.message="コンパイラを起動できません。";return result;}
    Handle child,thread;child.h=pi.hProcess;thread.h=pi.hThread;
    if(!AssignProcessToJobObject(job.h,child.h) || ResumeThread(thread.h)==DWORD(-1)){
        TerminateProcess(child.h,2);WaitForSingleObject(child.h,5000);result.message="試行を開始できません。";return result;
    }
    if(WaitForSingleObject(child.h,45000)!=WAIT_OBJECT_0){
        TerminateJobObject(job.h,2);WaitForSingleObject(child.h,5000);result.message="45秒でコンパイルを打ち切りました。";return result;
    }
    DWORD code=1;GetExitCodeProcess(child.h,&code);
    if(code!=0){result.message=Diagnostics(dir/"build.log");return result;}
    result.ok=Decode(dir/"preview.obj",std::span(result.marks).first(cells.size()));
    result.message=result.ok?"試行成功":"コンパイル結果を読み取れません。";return result;
}
}
