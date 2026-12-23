# K1 — the layer of LibreOffice (0.28.5): what the packages' own scripts would do at their installation, and what K1 never
# reads. Sourced by scripts/zbuduj-strefe.sh after the packages are unpacked, with $WA — the layer's tree. Debian keeps a
# few of its files outside /usr/lib/libreoffice behind links, filled by those scripts (dpkg): here they are plain files.
LO=$WA/usr/lib/libreoffice
rm -rf "$LO/share/registry/main.xcd" "$LO/share/psprint/psprint.conf" "$LO/share/uno_packages/cache" "$LO/share/prereg/bundled"
mv "$LO/share/.registry/main.xcd" "$LO/share/registry/main.xcd"
rmdir "$LO/share/.registry" 2>/dev/null || rm -rf "$LO/share/.registry"
cp "$WA/etc/libreoffice/psprint.conf" "$LO/share/psprint/psprint.conf"
mkdir -p "$LO/share/uno_packages/cache" "$LO/share/prereg/bundled"
install -m 0444 "$K1_REPO/strefy/libreoffice/k1.xcd" "$LO/share/registry/k1.xcd"
# K1's theme: a layer of the registry over the one above, chosen by K1_MOTYW (gosc/aplikacja.c), and a GTK theme
for m in jasny ciemny; do
    install -D -m 0444 "$K1_REPO/strefy/libreoffice/$m/k1.xcd" "$LO/share/k1/$m/k1.xcd"
done
sed -i 's|/share/registry res:|/share/registry xcsxcu:${BRAND_BASE_DIR}/share/k1/${K1_MOTYW} res:|' "$LO/program/fundamentalrc"
grep -q 'share/k1/${K1_MOTYW}' "$LO/program/fundamentalrc" || blad "warstwa LibreOffice: fundamentalrc ma inny układ"
for m in gtk.css gtk-dark.css wspolny.css; do
    install -D -m 0444 "$K1_REPO/strefy/libreoffice/motyw/$m" "$WA/usr/share/themes/K1/gtk-3.0/$m"
done
# The language, measures and page of a document: of all languages of locales-all, K1's two (their files that are the same as
# another language's are links to it in the package — plain files here)
mv "$WA/usr/lib/locale" "$WA/usr/lib/locale.wszystkie"
mkdir "$WA/usr/lib/locale"
for m in pl_PL.utf8 en_GB.utf8; do cp -rL "$WA/usr/lib/locale.wszystkie/$m" "$WA/usr/lib/locale/$m"; done
rm -rf "$WA/usr/lib/locale.wszystkie"
rm -f "$WA/etc/fonts/conf.d/30-opensymbol.conf"
[ ! -f "$WA/usr/share/fontconfig/conf.avail/30-opensymbol.conf" ] ||
    cp "$WA/usr/share/fontconfig/conf.avail/30-opensymbol.conf" "$WA/etc/fonts/conf.d/30-opensymbol.conf"
# The types of files are the base image's list (K1 names the program: K1_OTWIERANIE_STREF); no menus, no other desktops,
# no scripts to start it (the zone has no shell: gosc runs soffice.bin), no pictures of the start (K1's start screen is there)
rm -rf "$WA/usr/share/mime" "$WA/usr/share/applications" "$WA/usr/share/metainfo" "$WA/usr/share/mime-info" \
    "$WA/usr/share/application-registry" "$WA/usr/share/apport" "$WA/usr/share/icons" "$WA/usr/bin" "$WA/var" \
    "$WA/etc/apparmor.d" "$WA/etc/libreoffice" "$LO/program/soffice" "$LO/program/unopkg" "$LO/program/senddoc" \
    "$LO/program/oosplash" "$LO"/program/intro*.png "$LO/share/xdg"
for f in pl_PL en_GB; do
    [ -s "$WA/usr/lib/locale/$f.utf8/LC_CTYPE" ] || blad "warstwa LibreOffice bez języka $f"
done
for f in program/soffice.bin share/registry/main.xcd share/registry/k1.xcd program/libvclplug_gtk3lo.so; do
    [ -s "$LO/$f" ] || blad "warstwa LibreOffice bez $f"
done
