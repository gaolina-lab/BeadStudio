#include "shell.h"
#ifdef Q_OS_WIN
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QImageReader>
#include <QDir>
#include <QFileInfo>
#include <QScopeGuard>
#include <QTemporaryDir>
#include <qt_windows.h>
#include <shlobj.h>
#include <propsys.h>

namespace {
const QString title=QStringLiteral("赛博拼豆");
constexpr wchar_t identity[]=L"BeadStudio.Local";
// PKEY_AppUserModel_ID. Defining the key locally keeps this compatible with
// SDKs that declare it but don't ship its actual GUID in an import library.
constexpr PROPERTYKEY appId={{0x9f4c2855,0x9f79,0x4b39,{0xa8,0xd0,0xe1,0xd4,0x2d,0xe1,0xd5,0xf3}},5};

template<class Interface> struct Com {
    Interface *p=nullptr;
    ~Com(){if(p)p->Release();}
    Interface *operator->()const{return p;}
    Com()=default;
    Com(const Com &)=delete;
    Com &operator=(const Com &)=delete;
};

bool shellLink(const QString &path,const QString &exe,bool write,bool requireId){
    Com<IShellLinkW> link;
    Com<IPersistFile> file;
    Com<IPropertyStore> props;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link.p)))||
       FAILED(link->QueryInterface(IID_PPV_ARGS(&file.p)))||
       FAILED(link->QueryInterface(IID_PPV_ARGS(&props.p))))return false;
    const auto native=QDir::toNativeSeparators(path).toStdWString();
    if(write){
        auto target=QDir::toNativeSeparators(exe).toStdWString();
        const auto dir=QDir::toNativeSeparators(QFileInfo(exe).absolutePath()).toStdWString();
        PROPVARIANT value{};
        value.vt=VT_LPWSTR;
        value.pwszVal=const_cast<wchar_t*>(identity);
        return SUCCEEDED(link->SetPath(target.c_str()))&&
               SUCCEEDED(link->SetWorkingDirectory(dir.c_str()))&&
               SUCCEEDED(link->SetIconLocation(target.c_str(),0))&&
               SUCCEEDED(link->SetDescription(title.toStdWString().c_str()))&&
               SUCCEEDED(props->SetValue(appId,value))&&SUCCEEDED(props->Commit())&&
               SUCCEEDED(file->Save(native.c_str(),TRUE));
    }
    // Read only the link metadata, without following it or attempting to
    // reconnect missing network drives.
    wchar_t target[32768]{}, args[1024]{};
    if(FAILED(file->Load(native.c_str(),STGM_READ))||
       FAILED(link->GetPath(target,32768,nullptr,SLGP_RAWPATH))||
       FAILED(link->GetArguments(args,1024))||args[0])return false;
    if(QDir::fromNativeSeparators(QString::fromWCharArray(target)).compare(exe,Qt::CaseInsensitive))return false;
    if(!requireId)return true;
    PROPVARIANT id{};
    auto clear=qScopeGuard([&]{PropVariantClear(&id);});
    return SUCCEEDED(props->GetValue(appId,&id))&&id.vt==VT_LPWSTR&&id.pwszVal&&wcscmp(id.pwszVal,identity)==0;
}

bool ensureLink(const QDir &folder,const QString &exe,bool remove){
    if(folder.path().isEmpty()||!folder.exists()||!QFileInfo(exe).isFile())return false;
    QString candidate;
    bool ok=true;
    for(int i=1;i<=100;++i){
        const QString path=folder.filePath(title+(i==1?QString():QString(" (%1)").arg(i))+".lnk");
        // Inspect the .lnk itself. QFileInfo on Windows follows a shortcut's
        // target, making an unrelated or broken link look like a free slot.
        auto native=QDir::toNativeSeparators(path).toStdWString();
        DWORD flags=GetFileAttributesW(native.c_str());
        if(flags!=INVALID_FILE_ATTRIBUTES){
            if((flags&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT))||
               !shellLink(path,exe,false,remove))continue;
            if(!remove)return true;
            if(!DeleteFileW(native.c_str()))ok=false;
        }else if(GetLastError()==ERROR_FILE_NOT_FOUND&&candidate.isEmpty())candidate=path;
    }
    if(remove)return ok;
    if(candidate.isEmpty())return false;
    QTemporaryDir temp(folder.filePath(".bead-link-XXXXXX"));
    if(!temp.isValid())return false;
    const QString staging=temp.filePath("entry.lnk");
    if(!shellLink(staging,exe,true,true)||!shellLink(staging,exe,false,true))return false;
    // A same-volume rename without REPLACE_EXISTING protects even a new
    // file created by the user between our scan and the final rename.
    if(!MoveFileExW(QDir::toNativeSeparators(staging).toStdWString().c_str(),
                    QDir::toNativeSeparators(candidate).toStdWString().c_str(),MOVEFILE_WRITE_THROUGH))
        return false;
    return shellLink(candidate,exe,false,true);
}

bool entry(REFKNOWNFOLDERID id,bool remove=false){
    HRESULT init=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);
    if(FAILED(init)&&init!=RPC_E_CHANGED_MODE)return false;
    auto done=qScopeGuard([&]{if(SUCCEEDED(init))CoUninitialize();});
    PWSTR path=nullptr;
    auto cleanup=qScopeGuard([&]{CoTaskMemFree(path);});
    if(FAILED(SHGetKnownFolderPath(id,KF_FLAG_DEFAULT,nullptr,&path))||!path||!*path)return false;
    return ensureLink(QDir(QString::fromWCharArray(path)),QCoreApplication::applicationFilePath(),remove);
}
}

QString createDesktopIcon(){
    if(entry(FOLDERID_Desktop))return {};
    return QStringLiteral("桌面图标未创建。请确认桌面可写，再从设置中选择“恢复桌面图标”。");
}

int installationCommand(){
    const auto args=QCoreApplication::arguments();
    if(args.size()!=2)return -1;
    const auto command=args.at(1);
    if(command=="--setup-check"){
        // Check the generated Qt icon, the native executable icon and the
        // two decoders needed for import without touching a user's library.
        const auto formats=QImageReader::supportedImageFormats();
        const auto icon=QGuiApplication::windowIcon().pixmap(32,32);
        const auto group=FindResourceW(GetModuleHandleW(nullptr),MAKEINTRESOURCEW(1),MAKEINTRESOURCEW(14));
        return group&&!icon.isNull()&&formats.contains("png")&&formats.contains("jpeg")?0:1;
    }
    if(command=="--setup-menu")return entry(FOLDERID_Programs)?0:1;
    if(command=="--setup-desktop")return entry(FOLDERID_Desktop)?0:1;
    if(command=="--uninstall-shortcuts"){
        const bool desktop=entry(FOLDERID_Desktop,true);
        return entry(FOLDERID_Programs,true)&&desktop?0:1;
    }
    return -1;
}
#endif
