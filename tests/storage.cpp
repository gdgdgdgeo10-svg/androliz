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
        QFile f(tmp.filePath(name+".avd/config.ini"));
        assert(f.open(QIODevice::ReadOnly));
        assert(f.readAll().contains("disk.dataPartition.size="+QByteArray::number(gb)+"G\n"));
        f.close();
        assert(Setup::save(f.fileName(),"existing"));
        assert(Setup::createDevice(gb).isEmpty());
        assert(f.open(QIODevice::ReadOnly) && f.readAll()=="existing");
    }
    assert(!Setup::createDevice(5).isEmpty() && !Setup::createDevice(129).isEmpty());
}
