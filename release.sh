#!/bin/zsh
# Baut, signiert und notarisiert dist/Quadverse-<Version>.dmg.
# Dazu dist/appcast.xml für Sparkle: gehört an jedes Release, sonst findet die App keine neue Version.
# Der private Schlüssel liegt im Schlüsselbund oder in der Datei SPARKLE_KEY.
# Die App entsteht in dist/mac, dist/Quadverse.app bleibt, wie sie ist.
# Aufruf: SIGN_ID="Developer ID Application: …" NOTARY_PROFILE=<notarytool-Profil> VERSION=0.1.0 ./release.sh
set -e -o pipefail
: ${SIGN_ID:?} ${NOTARY_PROFILE:?} ${VERSION:?}; export SIGN_ID VERSION
cd ${0:a:h}; export APP=$PWD/dist/mac/Quadverse.app; app/bau.sh; A=$APP; D=dist/Quadverse-$VERSION.dmg
notar() { xcrun notarytool submit $1 --keychain-profile $NOTARY_PROFILE --wait | tee /dev/stderr | grep 'status: Accepted' >/dev/null }   # kein grep -q: das schlösse die Pipe zu früh
ditto -c -k --keepParent $A dist/app.zip; notar dist/app.zip; xcrun stapler staple $A; rm dist/app.zip   # auch die App: so startet sie ohne Netz
T=$(mktemp -d); cp -R $A $T; ln -s /Applications $T/Applications; rm -f $D
hdiutil create -quiet -volname Quadverse -srcfolder $T -format UDZO $D
codesign -f -s $SIGN_ID --timestamp $D; notar $D; xcrun stapler staple $D
spctl -a -t open --context context:primary-signature -v $D; spctl -a -v $A; N=$(app/.build/artifacts/sparkle/Sparkle/bin/sign_update ${SPARKLE_KEY:+--ed-key-file} $SPARKLE_KEY $D); [[ $N == *edSignature=* ]]
G=https://github.com/klotzbrocken/Quadverse/releases
cat > dist/appcast.xml <<P
<?xml version="1.0" encoding="UTF-8"?>
<rss version="2.0" xmlns:sparkle="http://www.andymatuschak.org/xml-namespaces/sparkle"><channel><title>Quadverse</title><item>
<title>Quadverse $VERSION</title><pubDate>$(LC_ALL=C date -u '+%a, %d %b %Y %H:%M:%S +0000')</pubDate><link>$G/tag/v$VERSION</link>
<sparkle:version>$VERSION</sparkle:version><sparkle:shortVersionString>$VERSION</sparkle:shortVersionString><sparkle:minimumSystemVersion>14.0</sparkle:minimumSystemVersion>
<description><![CDATA[<p>Quadverse $VERSION is ready. <a href="$G/tag/v$VERSION">See what is new</a>.</p>]]></description>
<enclosure url="$G/download/v$VERSION/${D:t}" type="application/octet-stream" $N/>
</item></channel></rss>
P
xmllint --noout dist/appcast.xml; shasum -a 256 $D
