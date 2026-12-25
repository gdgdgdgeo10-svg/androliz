#include "../setup.h"
#include <cassert>
int main(){
    QTemporaryDir tmp;
    assert(tmp.isValid());
    qputenv("ANDROID_AVD_HOME",tmp.path().toUtf8());
    for(int gb:{6,8,12,16,24,32,64,128}){
        auto name=Setup::deviceName(gb);
        assert(Setup::play(name));
        assert(Setup::createDevice(gb).isEmpty());
        assert(Setup::profileDir(name)==tmp.filePath(name+".avd"));
        QFile f(tmp.filePath(name+".avd/config.ini"));
        assert(f.open(QIODevice::ReadOnly));
        assert(f.readAll().contains("disk.dataPartition.size="+QByteArray::number(gb)+"G\n"));
        f.close();
        assert(Setup::save(f.fileName(),"existing"));
        assert(Setup::createDevice(gb).isEmpty());
        assert(f.open(QIODevice::ReadOnly) && f.readAll()=="existing");
    }
    const auto name=Setup::deviceName(6);
    const auto relocated=tmp.filePath("data disk=2/"+name+".avd");
    assert(QDir().mkpath(relocated));
    const auto ini=tmp.filePath(name+".ini");
    const auto content=QByteArray("avd.ini.encoding=UTF-8\npath=")+relocated.toUtf8()+"\ntarget=android-35\n";
    assert(Setup::save(ini,content));
    assert(Setup::profileDir(name)==relocated);
    assert(Setup::createDevice(6).isEmpty());
    QFile existing(ini);
    assert(existing.open(QIODevice::ReadOnly) && existing.readAll()==content);
    existing.close();
    assert(Setup::save(ini,"path="+tmp.filePath("missing").toUtf8()+"\n"));
    assert(Setup::profileDir(name)==tmp.filePath(name+".avd"));
    assert(!Setup::createDevice(5).isEmpty() && !Setup::createDevice(129).isEmpty());
}
