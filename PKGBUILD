pkgname=orbit-android
pkgver=0.1.0
pkgrel=1
pkgdesc="Native Qt manager for Android Emulator"
arch=(x86_64)
license=('MIT')
depends=(qt6-base gcc-libs glibc)
optdepends=('jre21-openjdk: SDK command line tools')
source=(Orbit.pro main.cpp orbit.desktop LICENSE)
sha256sums=(SKIP SKIP SKIP SKIP)
build() {
  qmake6 Orbit.pro
  make
}
package() {
  install -Dm755 orbit "$pkgdir/usr/bin/orbit"
  install -Dm644 orbit.desktop "$pkgdir/usr/share/applications/orbit.desktop"
  install -Dm644 LICENSE "$pkgdir/usr/share/licenses/$pkgname/LICENSE"
}
