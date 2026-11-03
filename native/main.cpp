#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <gdiplus.h>
#include <filesystem>
#include <fstream>
#include <array>
#include <string>
#include <algorithm>
#include <memory>
#include <cstring>

#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdiplus.lib")

namespace fs = std::filesystem;
namespace {
constexpr wchar_t kTitle[] = L"TMP独家模组导出工具";
constexpr COLORREF kBg = RGB(243, 241, 236), kPanel = RGB(255, 255, 255);
constexpr COLORREF kInk = RGB(31, 39, 35), kMuted = RGB(104, 115, 108);
constexpr COLORREF kAccent = RGB(239, 83, 48);
constexpr int ID_GAME = 100, ID_LIST = 101, ID_TARGET = 102,
              ID_EXPORT = 104, ID_RESCAN = 105, ID_ORDER = 106, ID_LOCATE = 107;
constexpr int IDR_ORDER_ONE = 201, IDR_ORDER_TWO = 202;
constexpr int IDI_APP_ICON = 101;
struct Mod { const wchar_t* name; const wchar_t* group; const wchar_t* game; const wchar_t* dir; };
constexpr std::array<Mod, 10> kMods{{
 {L"skoda_car.mp", L"斯柯达轿车", L"both", L"game"},
 {L"ai_wheels.mp", L"斯柯达轿车", L"both", L"game"},
 {L"sh_skoda_car.mp", L"斯柯达轿车", L"both", L"shared"},
 {L"accessory_pack.mp", L"配件包", L"both", L"game"},
 {L"sh_accessory_pack.mp", L"配件包", L"both", L"shared"},
 {L"hq_final.mp", L"地图编辑", L"ets2", L"game"},
 {L"cd_changes.mp", L"地图编辑", L"ets2", L"game"},
 {L"sh_event.mp", L"地图编辑", L"ets2", L"shared"},
 {L"data2.mp", L"地图编辑", L"ets2", L"shared"},
 {L"event.mp", L"地图编辑", L"ets2", L"game"}
}};
struct Row { fs::path source; bool exists=false; };
struct App {
 HWND window{}, gameLabel{}, game{}, list{}, installPath{}, installLabel{}, target{}, targetLabel{}, status{}, exportButton{}, locateButton{};
 HFONT body{}, heading{}; HBRUSH bg{}, panel{}; HIMAGELIST rowHeight{};
 fs::path install, manualInstall; std::array<Row,10> rows{}; bool ats=false, installValid=false;
 ULONG_PTR gdiplusToken{}; IStream* orderStreams[2]{};
 std::unique_ptr<Gdiplus::Bitmap> orderImages[2];
} app;
HINSTANCE gInstance{};

std::wstring ReadFile(const fs::path& path) {
 std::ifstream f(path, std::ios::binary);
 if (!f) return {};
 std::string bytes((std::istreambuf_iterator<char>(f)), {});
 if (bytes.empty()) return {};
 bool hasBom=false;
 if (bytes.size()>=3 && (unsigned char)bytes[0]==0xef && (unsigned char)bytes[1]==0xbb && (unsigned char)bytes[2]==0xbf) {
  bytes.erase(0,3);
  hasBom=true;
 }
 if (bytes.empty()) return {};
 int n=MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), (int)bytes.size(), nullptr, 0);
 if (!n) {
  if(!hasBom){
   n=MultiByteToWideChar(CP_ACP, 0, bytes.data(), (int)bytes.size(), nullptr, 0);
   if(!n)return {};
   std::wstring out(n,L'\0');
   MultiByteToWideChar(CP_ACP,0,bytes.data(),(int)bytes.size(),out.data(),n);
   return out;
  }
  return {};
 }
 std::wstring out(n,L'\0');
 int result=MultiByteToWideChar(CP_UTF8,0,bytes.data(),(int)bytes.size(),out.data(),n);
 if(!result)return {};
 return out;
}
std::wstring JsonString(const std::wstring& s, size_t& i) {
 std::wstring out;
 if (i>=s.size() || s[i]!=L'"') return out;
 i++;
 while (i<s.size()) {
  wchar_t c=s[i++];
  if(c==L'"') break;
  if(c==L'\\') {
   if(i>=s.size()) return {};
   c=s[i++];
   if(c==L'u') {
    if(i+4>s.size()) return {};
    wchar_t v=0;
    for(int k=0;k<4;k++){
     wchar_t h=s[i++];
     if((h>=L'0'&&h<=L'9')) v=(wchar_t)(v*16+(h-L'0'));
     else if((h>=L'a'&&h<=L'f')) v=(wchar_t)(v*16+(h-L'a'+10));
     else if((h>=L'A'&&h<=L'F')) v=(wchar_t)(v*16+(h-L'A'+10));
     else return {};
    }
    out+=v;
    continue;
   }
   switch(c){
    case L'n':c=L'\n';break;
    case L'r':c=L'\r';break;
    case L't':c=L'\t';break;
    case L'b':c=L'\b';break;
    case L'f':c=L'\f';break;
    case L'"':case L'\\':case L'/':break;
    default:return {};
   }
  }
  out+=c;
 }
 return out;
}
bool JsonSkipValue(const std::wstring& s, size_t& i) {
 while(i<s.size()&&iswspace(s[i]))i++;
 if(i>=s.size())return false;
 wchar_t c=s[i];
 if(c==L'"'){JsonString(s,i);return true;}
 if(c==L'{'||c==L'['){
  wchar_t end=c==L'{'?L'}':L']';i++;
  while(i<s.size()){
   while(i<s.size()&&iswspace(s[i]))i++;
   if(i<s.size()&&s[i]==end){i++;return true;}
   if(c==L'{'){
    if(!JsonString(s,i).empty()){while(i<s.size()&&iswspace(s[i]))i++;if(i<s.size()&&s[i]==L':')i++;}
    else return false;
   }
   if(!JsonSkipValue(s,i))return false;
   while(i<s.size()&&iswspace(s[i]))i++;
   if(i<s.size()&&s[i]==L',')i++;
  }
  return false;
 }
 while(i<s.size()&&!iswspace(s[i])&&s[i]!=L','&&s[i]!=L'}'&&s[i]!=L']')i++;
 return true;
}
fs::path InstallPath() {
 PWSTR roaming=nullptr;
 if(FAILED(SHGetKnownFolderPath(FOLDERID_RoamingAppData,0,nullptr,&roaming))) return {};
 fs::path config=fs::path(roaming)/L"TruckersMP"/L"launcher-options.json";
 CoTaskMemFree(roaming);
 auto json=ReadFile(config);
 size_t i=0;
 if(json.empty())return {};
 while(i<json.size()&&iswspace(json[i]))i++;
 if(i>=json.size()||json[i]!=L'{')return {};
 i++;
 while(i<json.size()) {
  while(i<json.size()&&(iswspace(json[i])||json[i]==L','))i++;
  if(i>=json.size()||json[i]==L'}')break;
  auto key=JsonString(json,i);
  if(key.empty())return {};
  while(i<json.size()&&(iswspace(json[i])||json[i]==L':'))i++;
  if(key==L"installPath") {
   auto value=JsonString(json,i);
   return value.empty()?fs::path{}:fs::path(value);
  }
  if(!JsonSkipValue(json,i))return {};
 }
 return {};
}
std::wstring GameName(){return app.ats?L"American Truck Simulator":L"Euro Truck Simulator 2";}
fs::path DefaultTarget(){PWSTR p=nullptr;if(FAILED(SHGetKnownFolderPath(FOLDERID_Documents,0,nullptr,&p)))return {};fs::path out=fs::path(p)/GameName()/L"mod";CoTaskMemFree(p);return out;}
void LoadOrderImages(){
 const int ids[]={IDR_ORDER_ONE,IDR_ORDER_TWO};
 for(int i=0;i<2;++i){
  HRSRC resource=FindResourceW(gInstance,MAKEINTRESOURCEW(ids[i]),RT_RCDATA);
  if(!resource)continue;
  DWORD size=SizeofResource(gInstance,resource);
  HGLOBAL loaded=LoadResource(gInstance,resource);
  const void* data=LockResource(loaded);
  if(!data||!size)continue;
  HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,size);
  if(!memory)continue;
  void* copy=GlobalLock(memory);
  if(!copy){
   GlobalFree(memory);
   continue;
  }
  memcpy(copy,data,size);
  GlobalUnlock(memory);
  IStream* stream=nullptr;
  HRESULT hr=CreateStreamOnHGlobal(memory,TRUE,&stream);
  if(FAILED(hr)){
   GlobalFree(memory);
   continue;
  }
  app.orderStreams[i]=stream;
  app.orderImages[i].reset(Gdiplus::Bitmap::FromStream(stream,FALSE));
  if(!app.orderImages[i]||app.orderImages[i]->GetLastStatus()!=Gdiplus::Ok){
   app.orderImages[i].reset();
   if(app.orderStreams[i]){
    app.orderStreams[i]->Release();
    app.orderStreams[i]=nullptr;
   }
  }
 }
}
void SetStatus(const std::wstring& s){SetWindowTextW(app.status,s.c_str());}
void Scan() {
 app.install=app.manualInstall.empty()?InstallPath():app.manualInstall;
 std::error_code pathError;
 app.installValid=!app.install.empty()&&fs::is_directory(app.install/L"data",pathError);
 if(pathError){
  app.installValid=false;
  SetStatus(L"访问安装目录时出错 (错误码: "+std::to_wstring(pathError.value())+L")");
 }
 if(app.target){fs::path target=DefaultTarget();SetWindowTextW(app.target,target.c_str());}
 for(size_t i=0;i<kMods.size();++i){const auto&m=kMods[i];auto& r=app.rows[i];
  r.source.clear(); r.exists=false;
  if(app.ats&&std::wstring(m.game)==L"ets2")continue;
  if(!app.installValid)continue;
  fs::path base=app.install/L"data"/(std::wstring(m.dir)==L"shared"?L"shared":app.ats?L"ats":L"ets2")/L"mods";
  r.source=base/m.name; std::error_code ec; r.exists=fs::is_regular_file(r.source,ec);
  if(ec&&ec!=std::errc::no_such_file_or_directory){
   SetStatus(L"检查文件 "+std::wstring(m.name)+L" 时出错");
  }
 }
 ListView_DeleteAllItems(app.list);
 for(size_t i=0;i<kMods.size();++i){const auto&m=kMods[i];auto&r=app.rows[i]; LVITEMW item{};item.mask=LVIF_TEXT|LVIF_PARAM; item.iItem=(int)i;item.pszText=(LPWSTR)m.name;item.lParam=(LPARAM)i;
  int row=ListView_InsertItem(app.list,&item);
  if(row==-1)continue;
  std::wstring source=std::wstring(m.dir)==L"shared"?L"shared目录":L"游戏目录";
  ListView_SetItemText(app.list,row,1,(LPWSTR)m.group); ListView_SetItemText(app.list,row,2,(LPWSTR)source.c_str());
  std::wstring state=app.ats&&std::wstring(m.game)==L"ets2"?L"仅限 ETS2":r.exists?L"已找到":app.installValid?L"文件缺失":L"未识别安装目录";
  ListView_SetItemText(app.list,row,3,(LPWSTR)state.c_str());
 }
 const bool any=std::any_of(app.rows.begin(),app.rows.end(),[](const Row&r){return r.exists;});
 EnableWindow(app.exportButton,any);
 if(app.installPath)SetWindowTextW(app.installPath,app.install.c_str());
 ShowWindow(app.locateButton,SW_SHOW);
 if(!pathError){
  SetStatus(!app.installValid?L"未能识别安装目录 · 请定位 TruckersMP\\installation 文件夹":any?L"扫描完成 · 将自动复制全部可用文件":L"未找到当前游戏的清单文件 · 可重新定位目录或切换游戏");
 }
}
bool ValidateTmpInstallPath(const fs::path& candidate){
 std::error_code ec;
 if(!fs::is_directory(candidate/L"data",ec)||ec)return false;
 fs::path dataDir=candidate/L"data";
 bool hasEts2=fs::is_directory(dataDir/L"ets2",ec)&&!ec;
 bool hasAts=fs::is_directory(dataDir/L"ats",ec)&&!ec;
 bool hasShared=fs::is_directory(dataDir/L"shared",ec)&&!ec;
 return hasEts2||hasAts||hasShared;
}
void ChooseInstallFolder(){
 IFileDialog* dialog=nullptr;
 if(FAILED(CoCreateInstance(CLSID_FileOpenDialog,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&dialog))))return;
 DWORD options=0;dialog->GetOptions(&options);
 dialog->SetOptions(options|FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST);
 dialog->SetTitle(L"选择 TruckersMP installation 文件夹");
 std::error_code initialError;
 if(!app.install.empty()&&fs::is_directory(app.install,initialError)){
  IShellItem* initial=nullptr;
  if(SUCCEEDED(SHCreateItemFromParsingName(app.install.c_str(),nullptr,IID_PPV_ARGS(&initial)))){
   dialog->SetFolder(initial);initial->Release();
  }
 }
 if(SUCCEEDED(dialog->Show(app.window))){
  IShellItem* item=nullptr;
  if(SUCCEEDED(dialog->GetResult(&item))){
   PWSTR value=nullptr;
   if(SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH,&value))){
    fs::path candidate=value;CoTaskMemFree(value);
    if(ValidateTmpInstallPath(candidate)){
     app.manualInstall=std::move(candidate);Scan();
     const bool any=std::any_of(app.rows.begin(),app.rows.end(),[](const Row&r){return r.exists;});
     if(!any)MessageBoxW(app.window,L"目录格式有效，但当前游戏中没有找到清单列出的 TMP 模组。请检查游戏选择，或点击“更改目录”重试。",L"未找到模组文件",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
    }
    else MessageBoxW(app.window,L"所选文件夹不是有效的 TruckersMP 安装目录。目录中需要包含 data\\ets2、data\\ats 或 data\\shared。当前路径未更改。",L"目录无效",MB_OK|MB_ICONERROR|MB_SETFOREGROUND);
   }
   item->Release();
  }
 }
 dialog->Release();
}
void RescanFromPathField(){
 int length=GetWindowTextLengthW(app.installPath);
 std::wstring value((size_t)length+1,L'\0');
 GetWindowTextW(app.installPath,value.data(),length+1);
 value.resize(length);
 fs::path candidate(value);
 if(value.empty()||candidate.lexically_normal()!=app.install.lexically_normal()){
  if(value.empty()||!ValidateTmpInstallPath(candidate)){
   MessageBoxW(app.window,L"输入的路径不是有效的 TruckersMP installation 目录。路径中需要包含 data\\ets2、data\\ats 或 data\\shared。当前使用的路径保持不变。",L"TMP 路径无效",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
   SetWindowTextW(app.installPath,app.install.c_str());
   SetStatus(L"TMP 路径无效 · 已保留原路径，请修正后重新扫描");
   return;
  }
  app.manualInstall=std::move(candidate);
 }
 Scan();
 const bool any=std::any_of(app.rows.begin(),app.rows.end(),[](const Row&r){return r.exists;});
 if(app.installValid&&!any)MessageBoxW(app.window,L"目录有效，但当前游戏中没有找到清单列出的 TMP 模组。请检查游戏选择，或修改 TMP 路径后重新扫描。",L"未找到模组文件",MB_OK|MB_ICONWARNING|MB_SETFOREGROUND);
}
void ShowExportNotice(const std::wstring& message, UINT icon, const wchar_t* title){
 SetStatus(message);
 MessageBoxW(app.window,message.c_str(),title,MB_OK|icon|MB_SETFOREGROUND);
}
void Export() {
 fs::path target=DefaultTarget();
 if(target.empty()){ShowExportNotice(L"无法定位 Windows 文档目录，未复制任何文件。",MB_ICONERROR,L"复制失败");return;}
 std::error_code ec;
 fs::create_directories(target,ec);
 if(ec){
  ShowExportNotice(L"无法创建目标文件夹：\n"+target.wstring()+L"\n\n错误码："+std::to_wstring(ec.value()),MB_ICONERROR,L"复制失败");
  return;
 }
 int copied=0,replaced=0,failed=0;
 std::wstring failedFiles;
 auto recordFailure=[&](const wchar_t* name){
  if(!failedFiles.empty())failedFiles+=L"\n";
  failedFiles+=L"• ";failedFiles+=name;
 };
 for(size_t i=0;i<kMods.size();++i){
  auto&r=app.rows[i];
  if(!r.exists)continue;
  fs::path to=target/(fs::path(kMods[i].name).stem().wstring()+L".scs");
  ec.clear();
  uintmax_t sourceSize=fs::file_size(r.source,ec);
  if(ec||sourceSize==0||sourceSize>1024*1024*1024){
   failed++;
   recordFailure(kMods[i].name);
   continue;
  }
  fs::path tempPath=target/(fs::path(kMods[i].name).stem().wstring()+L".tmp");
  ec.clear();
  fs::copy_file(r.source,tempPath,fs::copy_options::overwrite_existing,ec);
  if(ec){
   failed++;
   recordFailure(kMods[i].name);
   continue;
  }
  ec.clear();
  bool existed=fs::exists(to,ec);
  if(ec){
   fs::remove(tempPath,ec);
   failed++;
   continue;
  }
  if(!MoveFileExW(tempPath.c_str(),to.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
   fs::remove(tempPath,ec);
   failed++;
   recordFailure(kMods[i].name);
  }
  else{
   if(existed)replaced++;
   else copied++;
  }
 }
 std::wstring message=L"新增："+std::to_wstring(copied)+L" 个\n覆盖："+std::to_wstring(replaced)+L" 个\n失败："+std::to_wstring(failed)+L" 个\n\n保存位置：\n"+target.wstring();
 if(failed){
  message+=L"\n\n失败文件：\n"+failedFiles;
  ShowExportNotice(message,copied+replaced?MB_ICONWARNING:MB_ICONERROR,copied+replaced?L"复制部分完成":L"复制失败");
 }else{
  ShowExportNotice(message,MB_ICONINFORMATION,L"复制完成");
 }
}
void Font(HWND w,HFONT f){SendMessageW(w,WM_SETFONT,(WPARAM)f,TRUE);}
HWND Label(HWND p,const wchar_t*t,int x,int y,int w,int h,bool large=false){HWND c=CreateWindowW(L"STATIC",t,WS_CHILD|WS_VISIBLE|SS_LEFT,x,y,w,h,p,nullptr,nullptr,nullptr);Font(c,large?app.heading:app.body);return c;}
HWND Button(HWND p,const wchar_t*t,int id,int x,int y,int w,int h){HWND c=CreateWindowW(L"BUTTON",t,WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_OWNERDRAW,x,y,w,h,p,(HMENU)(INT_PTR)id,nullptr,nullptr);Font(c,app.body);return c;}
void Layout(HWND w){RECT r;GetClientRect(w,&r);int width=r.right;int margin=28;
 MoveWindow(app.gameLabel,margin,104,100,28,TRUE);
 MoveWindow(app.game,margin,142,260,36,TRUE);MoveWindow(GetDlgItem(w,ID_RESCAN),width-margin-92,142,92,36,TRUE);
 MoveWindow(app.list,margin,198,width-margin*2,330,TRUE);
 MoveWindow(app.installLabel,margin,540,220,26,TRUE);
 MoveWindow(app.installPath,margin,572,width-margin*2-164,36,TRUE);
 MoveWindow(app.locateButton,width-margin-150,572,150,36,TRUE);
 MoveWindow(app.targetLabel,margin,620,160,26,TRUE);
 MoveWindow(app.target,margin,650,width-margin*2,36,TRUE);
 MoveWindow(GetDlgItem(w,ID_ORDER),margin,704,160,42,TRUE);MoveWindow(app.exportButton,width-margin-176,704,176,42,TRUE);
 MoveWindow(app.status,margin,754,width-margin*2,26,TRUE);
 HWND h=GetDlgItem(w,ID_LIST);int full=width-margin*2;ListView_SetColumnWidth(h,0,full*31/100);ListView_SetColumnWidth(h,1,full*18/100);ListView_SetColumnWidth(h,2,full*18/100);ListView_SetColumnWidth(h,3,full*29/100);
}
LRESULT CALLBACK OrderProc(HWND w,UINT message,WPARAM wp,LPARAM lp){
 if(message==WM_PAINT){
  PAINTSTRUCT ps;HDC dc=BeginPaint(w,&ps);RECT r;GetClientRect(w,&r);
  Gdiplus::Graphics g(dc);g.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
  g.Clear(Gdiplus::Color(255,243,241,236));
  Gdiplus::FontFamily family(L"Segoe UI");Gdiplus::Font title(&family,24,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
  Gdiplus::Font body(&family,15,Gdiplus::FontStyleRegular,Gdiplus::UnitPixel);
  Gdiplus::SolidBrush ink(Gdiplus::Color(255,31,39,35)),muted(Gdiplus::Color(255,104,115,108));
  Gdiplus::StringFormat format;
  Gdiplus::RectF heading(32,22,(Gdiplus::REAL)r.right-64,38),note(32,62,(Gdiplus::REAL)r.right-64,48);
  g.DrawString(L"模组加载顺序",-1,&title,heading,&format,&ink);
  g.DrawString(L"从 ACTIVE MODS 顶部向下排列，靠上优先级更高。hvt_tourvego 是截图中的TMP的HVT(巴士)模组，本软件不会复制，如需使用，请手动复制。",-1,&body,note,&format,&muted);
  Gdiplus::Font caption(&family,14,Gdiplus::FontStyleBold,Gdiplus::UnitPixel);
  const int gap=24, margin=32, imageTop=124, bottom=30;
  const Gdiplus::REAL colW=(Gdiplus::REAL)(r.right-margin*2-gap)/2, maxH=(Gdiplus::REAL)r.bottom-imageTop-bottom;
  for(int i=0;i<2;++i){
   Gdiplus::RectF cap((Gdiplus::REAL)(margin+i*(colW+gap)),(Gdiplus::REAL)imageTop-26,colW,22);
   g.DrawString(i==0?L"排序截图 A":L"排序截图 B",-1,&caption,cap,&format,&ink);
   if(!app.orderImages[i])continue;
   Gdiplus::REAL iw=(Gdiplus::REAL)app.orderImages[i]->GetWidth(),ih=(Gdiplus::REAL)app.orderImages[i]->GetHeight();
   Gdiplus::REAL scale=std::min(colW/iw,maxH/ih),dw=iw*scale,dh=ih*scale;
   Gdiplus::REAL x=(Gdiplus::REAL)(margin+i*(colW+gap))+(colW-dw)/2,y=(Gdiplus::REAL)imageTop+(maxH-dh)/2;
   g.DrawImage(app.orderImages[i].get(),x,y,dw,dh);
  }
  EndPaint(w,&ps);return 0;
 }
 if(message==WM_CLOSE){DestroyWindow(w);return 0;}
 if(message==WM_DESTROY){EnableWindow(app.window,TRUE);SetForegroundWindow(app.window);return 0;}
 return DefWindowProcW(w,message,wp,lp);
}
void ShowOrder(){
 HWND viewer=CreateWindowExW(WS_EX_APPWINDOW,L"TmpModOrderWindow",L"模组加载顺序",WS_OVERLAPPEDWINDOW,
  CW_USEDEFAULT,CW_USEDEFAULT,980,860,app.window,nullptr,gInstance,nullptr);
 if(!viewer)return;EnableWindow(app.window,FALSE);ShowWindow(viewer,SW_SHOWMAXIMIZED);UpdateWindow(viewer);
}
LRESULT CALLBACK Proc(HWND w,UINT m,WPARAM a,LPARAM b){
 switch(m){
 case WM_CREATE:{app.window=w;INITCOMMONCONTROLSEX ic{sizeof(ic),ICC_LISTVIEW_CLASSES};InitCommonControlsEx(&ic);
  app.body=CreateFontW(-19,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");app.heading=CreateFontW(-34,0,0,0,FW_SEMIBOLD,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,DEFAULT_PITCH,L"Segoe UI");app.bg=CreateSolidBrush(kBg);app.panel=CreateSolidBrush(kPanel);
  Label(w,L"TruckersMP 独家模组导出工具",28,24,750,42,true);Label(w,L"复制指定TMP独家模组到本地Mod文件夹",30,70,820,28);
  app.gameLabel=Label(w,L"游戏",28,104,100,28);app.game=CreateWindowW(WC_COMBOBOXW,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|CBS_DROPDOWNLIST|WS_VSCROLL,28,142,260,160,w,(HMENU)(INT_PTR)ID_GAME,nullptr,nullptr);Font(app.game,app.body);SendMessageW(app.game,CB_ADDSTRING,0,(LPARAM)L"Euro Truck Simulator 2");SendMessageW(app.game,CB_ADDSTRING,0,(LPARAM)L"American Truck Simulator");SendMessageW(app.game,CB_SETCURSEL,0,0);
  Button(w,L"重新扫描",ID_RESCAN,0,0,92,36);
  app.list=CreateWindowW(WC_LISTVIEWW,L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|LVS_REPORT|LVS_SHOWSELALWAYS|LVS_SINGLESEL,28,198,900,386,w,(HMENU)(INT_PTR)ID_LIST,nullptr,nullptr);ListView_SetExtendedListViewStyle(app.list,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);app.rowHeight=ImageList_Create(1,32,ILC_COLOR32,1,1);ListView_SetImageList(app.list,app.rowHeight,LVSIL_SMALL);
  const wchar_t* heads[]={L"文件",L"内容",L"来源",L"状态"};for(int i=0;i<4;i++){LVCOLUMNW c{};c.mask=LVCF_TEXT|LVCF_WIDTH;c.pszText=(LPWSTR)heads[i];c.cx=140;ListView_InsertColumn(app.list,i,&c);}Font(app.list,app.body);
   app.installLabel=Label(w,L"TruckersMP 安装目录",28,540,220,26);app.installPath=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL|WS_BORDER,28,572,820,36,w,nullptr,nullptr,nullptr);Font(app.installPath,app.body);
   app.targetLabel=Label(w,L"固定导出位置",28,620,160,26);app.target=CreateWindowW(L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL|ES_READONLY|WS_BORDER,28,650,900,36,w,(HMENU)(INT_PTR)ID_TARGET,nullptr,nullptr);Font(app.target,app.body);
  Button(w,L"查看加载顺序",ID_ORDER,0,0,160,42);app.exportButton=Button(w,L"复制全部文件",ID_EXPORT,0,0,176,42);app.locateButton=Button(w,L"浏览…",ID_LOCATE,0,0,150,36);app.status=Label(w,L"正在扫描…",28,754,1008,26);Scan();return 0;}
 case WM_SIZE:Layout(w);return 0;
  case WM_COMMAND:
   switch(LOWORD(a)){
   case ID_GAME:if(HIWORD(a)==CBN_SELCHANGE){app.ats=SendMessageW(app.game,CB_GETCURSEL,0,0)==1;Scan();}break;
   case ID_RESCAN:RescanFromPathField();break;
   case ID_EXPORT:Export();break;
   case ID_ORDER:ShowOrder();break;
   case ID_LOCATE:ChooseInstallFolder();break;
   }return 0;
 case WM_GETMINMAXINFO:((MINMAXINFO*)b)->ptMinTrackSize={940,820};return 0;
 case WM_DRAWITEM:{auto*d=(DRAWITEMSTRUCT*)b;if(d->CtlType==ODT_BUTTON){bool primary=d->CtlID==ID_EXPORT;bool enabled=IsWindowEnabled(d->hwndItem);COLORREF color=primary?(enabled?kAccent:RGB(190,160,150)):kPanel;HBRUSH br=CreateSolidBrush(color);FillRect(d->hDC,&d->rcItem,br);DeleteObject(br);SetBkMode(d->hDC,TRANSPARENT);SetTextColor(d->hDC,primary?RGB(255,255,255):kInk);wchar_t text[128];GetWindowTextW(d->hwndItem,text,128);SelectObject(d->hDC,app.body);DrawTextW(d->hDC,text,-1,&d->rcItem,DT_CENTER|DT_VCENTER|DT_SINGLELINE);if(d->itemState&ODS_FOCUS){RECT f=d->rcItem;InflateRect(&f,-4,-4);DrawFocusRect(d->hDC,&f);}return TRUE;}break;}
 case WM_CTLCOLORSTATIC:case WM_CTLCOLOREDIT:case WM_CTLCOLORLISTBOX:{HDC dc=(HDC)a;HWND c=(HWND)b;if(m==WM_CTLCOLORSTATIC){SetBkMode(dc,TRANSPARENT);SetTextColor(dc,c==app.status?kMuted:kInk);return (LRESULT)app.bg;}SetBkMode(dc,OPAQUE);SetTextColor(dc,kInk);SetBkColor(dc,kPanel);return (LRESULT)app.panel;}
 case WM_ERASEBKGND:{RECT r;GetClientRect(w,&r);FillRect((HDC)a,&r,app.bg);return 1;}
 case WM_DESTROY:
  if(app.rowHeight)ImageList_Destroy(app.rowHeight);
  if(app.body)DeleteObject(app.body);
  if(app.heading)DeleteObject(app.heading);
  if(app.bg)DeleteObject(app.bg);
  if(app.panel)DeleteObject(app.panel);
  app.orderImages[0].reset();
  app.orderImages[1].reset();
  for(auto* stream:app.orderStreams){
   if(stream){
    stream->Release();
   }
  }
  app.orderStreams[0]=nullptr;
  app.orderStreams[1]=nullptr;
  if(app.gdiplusToken){
   Gdiplus::GdiplusShutdown(app.gdiplusToken);
   app.gdiplusToken=0;
  }
  PostQuitMessage(0);
  return 0;
 }return DefWindowProcW(w,m,a,b);
}
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE, PWSTR,int show){
 gInstance=instance;
 SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
 Gdiplus::GdiplusStartupInput gdiplus;
 Gdiplus::GdiplusStartup(&app.gdiplusToken,&gdiplus,nullptr);
 LoadOrderImages();
 WNDCLASSW wc{};
 wc.lpfnWndProc=Proc;
 wc.hInstance=instance;
 wc.lpszClassName=L"TmpModExporterWindow";
 wc.hCursor=LoadCursorW(nullptr,IDC_ARROW);
 wc.hIcon=LoadIconW(instance,MAKEINTRESOURCEW(IDI_APP_ICON));
 wc.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
 if(!RegisterClassW(&wc)){
  if(app.gdiplusToken)Gdiplus::GdiplusShutdown(app.gdiplusToken);
  return 1;
 }
 WNDCLASSW order{};
 order.lpfnWndProc=OrderProc;
 order.hInstance=instance;
 order.lpszClassName=L"TmpModOrderWindow";
 order.hCursor=LoadCursorW(nullptr,IDC_ARROW);
 order.hbrBackground=(HBRUSH)(COLOR_WINDOW+1);
 RegisterClassW(&order);
 HWND w=CreateWindowW(wc.lpszClassName,kTitle,WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,CW_USEDEFAULT,CW_USEDEFAULT,1080,820,nullptr,nullptr,instance,nullptr);
 if(!w){
  app.orderImages[0].reset();
  app.orderImages[1].reset();
  for(auto* stream:app.orderStreams)if(stream)stream->Release();
  if(app.gdiplusToken)Gdiplus::GdiplusShutdown(app.gdiplusToken);
  return 1;
 }
 ShowWindow(w,show);
 UpdateWindow(w);
 MSG msg;
 while(GetMessageW(&msg,nullptr,0,0)>0){
  TranslateMessage(&msg);
  DispatchMessageW(&msg);
 }
 return (int)msg.wParam;
}
