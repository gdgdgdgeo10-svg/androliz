pkgname=androliz
pkgver=0.8.6
pkgrel=1
pkgdesc="Native Qt manager for Android Emulator"
arch=(x86_64)
license=('MIT')
depends=(qt6-base libgcc libstdc++ glibc curl libarchive libpulse alsa-lib nss libx11 libxcomposite libxcursor libxrandr vulkan-icd-loader)
source=(androliz.pro main.cpp setup.h library.h display.h style.h eclipse.h web.h web.qrc index.html app.js style.css wallpaper.qrc eclipse.apk androliz.desktop LICENSE)
sha256sums=(SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP SKIP)
build() {
  mkdir -p web
  cp index.html app.js style.css web/
  qmake6 androliz.pro
  make
}
package() {
  install -Dm755 androliz "$pkgdir/usr/bin/androliz"
  install -Dm644 androliz.desktop "$pkgdir/usr/share/applications/androliz.desktop"
  install -Dm644 LICENSE "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
