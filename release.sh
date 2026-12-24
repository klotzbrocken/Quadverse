#!/bin/zsh
# Baut, signiert und notarisiert dist/Quadverse-<Version>.dmg.
# Aufruf: SIGN_ID="Developer ID Application: …" NOTARY_PROFILE=<notarytool-Profil> VERSION=0.1.0 ./release.sh
set -e -o pipefail
: ${SIGN_ID:?} ${NOTARY_PROFILE:?} ${VERSION:?}; export SIGN_ID VERSION
cd ${0:a:h}; app/bau.sh; A=dist/Quadverse.app; D=dist/Quadverse-$VERSION.dmg
notar() { xcrun notarytool submit $1 --keychain-profile $NOTARY_PROFILE --wait | tee /dev/stderr | grep 'status: Accepted' >/dev/null }   # kein grep -q: das schlösse die Pipe zu früh
ditto -c -k --keepParent $A dist/app.zip; notar dist/app.zip; xcrun stapler staple $A; rm dist/app.zip   # auch die App: so startet sie ohne Netz
T=$(mktemp -d); cp -R $A $T; ln -s /Applications $T/Applications; rm -f $D
hdiutil create -quiet -volname Quadverse -srcfolder $T -format UDZO $D
codesign -f -s $SIGN_ID --timestamp $D; notar $D; xcrun stapler staple $D
spctl -a -t open --context context:primary-signature -v $D; spctl -a -v $A; shasum -a 256 $D
