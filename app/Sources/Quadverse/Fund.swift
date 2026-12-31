import Foundation
#if canImport(simd)
import simd
#endif

/// Welche Waffe im Original an einer Stelle lag. Quake 3 hat dafür zu wenige Fundstücke, mehrere Waffen teilen sich eines. Wer in der Ära der Map spielt, bekommt hier die richtige,
/// alle anderen die gemeinsame Übersetzung. Im Spiel: BG_ItemGun
enum Fund {
    /// Nummern wie weapon_t: 2 Maschinenwaffe, 3 Schrot, 4 Granaten, 5 Raketen, 6 Strahl, 7 Schiene, 8 Plasma, 9 BFG, 11 bis 15 WP_ERA_SHOTGUN bis WP_ERA_FIVE. 50 mehr: nur Munition dafür
    private static let waffen: [Int: [String: Int]] = [   // Schlüssel wie era_t
        1: ["weapon_supershotgun": 3, "weapon_nailgun": 2, "weapon_supernailgun": 8, "weapon_grenadelauncher": 4, "weapon_rocketlauncher": 5, "weapon_lightning": 6],
        2: ["weapon_shotgun": 11, "weapon_supershotgun": 3, "weapon_machinegun": 2, "weapon_chaingun": 12, "weapon_hyperblaster": 8, "weapon_grenadelauncher": 4, "weapon_rocketlauncher": 5, "weapon_railgun": 7, "weapon_bfg": 9, "ammo_grenades": 13],
        4: ["ut_eightball": 5, "ut_flakcannon": 3, "ut_biorifle": 4, "sniperrifle": 7, "shockrifle": 13, "pulsegun": 8, "minigun2": 2, "ripper": 11, "warheadlauncher": 9, "bladehopper": 61],
        5: ["21": 12, "22": 2, "23": 5, "24": 8, "25": 14, "26": 4, "27": 13, "28": 3, "29": 9, "32": 15, "37": 58, "40": 62, "41": 52, "42": 59, "44": 55, "45": 64, "46": 65, "47": 4, "49": 53],
        6: ["rocketlauncher": 5, "flakcannon": 3, "biorifle": 4, "sniperrifle": 7, "classicsniperrifle": 11, "shockrifle": 13, "linkgun": 8, "minigun": 2, "redeemer": 9, "painter": 15, "classicsniperammopickup": 61, "minigunammopickup": 52, "assaultammopickup": 62],
        10: ["weapons_federation-photon-launcher": 5, "weapons_federation-assault-rifle": 3, "weapons_federation-burst-rifle": 2, "weapons_attrexian-rifle": 11, "weapons_federation-i-mod": 13, "weapons_klingon-tetryon": 12, "weapons_federation-grenade-launcher": 4,
             "weapons_federation-sniper-rifle": 7, "weapons_romulan-radgun": 9, "item_ammo_fed": 54, "item_ammo_plasma": 52, "item_ammo_idryll": 61],
        11: ["41": 3, "42": 2, "43": 12, "44": 7, "45": 8, "46": 5, "50": 9, "60": 6, "62": 4, "63": 4, "64": 14, "65": 15, "66": 59, "67": 53, "68": 53, "69": 52, "70": 7, "72": 52, "73": 58, "76": 62, "79": 55],
        12: ["weapon_9mmar": 2, "weapon_mp5": 2, "weapon_357": 13, "weapon_python": 13, "weapon_shotgun": 3, "weapon_crossbow": 7, "weapon_rpg": 5, "weapon_gauss": 9, "weapon_egon": 6, "weapon_hornetgun": 8, "weapon_handgrenade": 4, "weapon_satchel": 14, "weapon_tripmine": 15, "weapon_snark": 11, "ammo_357": 63],
        13: ["eightball": 5, "flakcannon": 3, "gesbiorifle": 4, "rifle": 7, "asmd": 13, "stinger": 8, "minigun": 2, "razorjack": 11, "automag": 12, "razorammo": 61],
        16: ["weapon_magnum": 12, "weapon_assaultrifle": 2, "weapon_shotgun": 3, "weapon_highvelocitygun": 13, "weapon_pulserifle": 8, "weapon_rocketlauncher": 5, "weapon_sniperrifle": 7, "weapon_quantumd": 9, "weapon_speargun": 11,
             "ammo_10mm": 52, "ammo_magnum": 62, "ammo_50mm": 63, "ammo_shotgun": 53, "ammo_plasma": 59, "ammo_pulse": 58, "ammo_sniperrifle": 57, "ammo_rockets": 55, "ammo_spidermine": 14, "ammo_spear": 61],
        17: ["weapongepgun": 5, "weaponsawedoffshotgun": 3, "weaponassaultshotgun": 11, "weaponrifle": 7, "weaponminicrossbow": 13, "weaponflamethrower": 6, "weaponplasmarifle": 8, "weaponassaultgun": 2, "weaponpistol": 12, "weaponstealthpistol": 12, "weaponlaw": 9, "weaponlam": 14,
             "ammo20mm": 54, "ammo10mm": 62, "ammo762mm": 52, "ammonapalm": 56, "ammodartpoison": 63]]

    static func gun(_ aera: Int, _ name: String) -> [(String, String)] { waffen[aera]?[name].map { [("gun", "\(aera * 100 + $0)")] } ?? [] }

    /// Drehung aus Unreal als Winkel in Quake 3. `voll` dreht dort, die Karten sind an y gespiegelt
    static func winkel(_ voll: (V3) -> V3) -> String {
        func achse(_ e: V3) -> V3 { let v = voll(V3(e.x, -e.y, e.z)); return V3(v.x, -v.y, v.z) }
        let vorn = achse(V3(1, 0, 0)), links = achse(V3(0, 1, 0)), oben = achse(V3(0, 0, 1))
        return [-asin(max(-1, min(1, vorn.z))), atan2(vorn.y, vorn.x), atan2(links.z, oben.z)].map { "\(Int(($0 * 180 / .pi).rounded()))" }.joined(separator: " ")
    }

    /// Unreal lässt Dinge schweben, wo sie stehen: in Regalen, auf Kisten, in der Luft. nil: Es liegt auf dem Boden. Höher als 58 reicht in Quake 3 niemand hinauf.
    static func haengt(_ q: V3, _ fest: (V3) -> Bool) -> V3? {
        guard !fest(q), let h = (1..<100).first(where: { fest(q - V3(0, 0, Float($0))) }).map(Float.init) else { return nil }
        let eng = [Float(-15), 15].contains { x in [Float(-15), 15].contains { y in [Float(2), 29].contains { fest(q + V3(x, y, $0 - h)) } } }
        return h > 24 || eng ? q - V3(0, 0, max(0, h - 58)) : nil
    }
}
