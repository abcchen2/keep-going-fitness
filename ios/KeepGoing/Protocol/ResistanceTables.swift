import Foundation

/// Resistance capabilities hard-coded in the official app, keyed by the device type / sub type
/// the machine reports (8802 for 2.0 boxes, 0xAB frames for 1.0 boxes). Port of ResistanceTables.kt.
///
/// Mode values are the app's ResistanceMode constants:
/// 0 = NO_READ_WRITE, 1 = ONLY_WRITE, 2 = ONLY_READ, 3 = READ_WRITE.
enum ResistanceTables {
    static let typeRowing = 9
    static let typeBike = 10
    static let typeElliptical = 11
    static let typeTreadmill = 12

    struct Caps {
        let mode: Int
        let max: Int
    }

    /// From V2Handler (official app 4.5.17), characteristic 0x8802.
    static func v2(_ type: Int, _ subType: Int) -> Caps {
        switch type {
        case typeElliptical:
            switch subType {
            case 1: return Caps(mode: 0, max: 24)
            case 17: return Caps(mode: 3, max: 24)
            case 18: return Caps(mode: 2, max: 8)
            case 19, 20, 21: return Caps(mode: 3, max: 24)
            case 22: return Caps(mode: 3, max: 40)
            default: return Caps(mode: 0, max: 24)
            }
        case typeBike: return bike(subType)
        case typeRowing: return Caps(mode: 0, max: 24)
        default: return Caps(mode: 2, max: 24)
        }
    }

    /// From V1Handler / BluetoothLeService (official app), 0xAB status frame byte 3/4.
    static func v1(_ type: Int, _ subType: Int) -> Caps {
        switch type {
        case typeElliptical:
            switch subType {
            case 1: return Caps(mode: 0, max: 24)
            case 17, 19: return Caps(mode: 3, max: 24)
            case 18: return Caps(mode: 2, max: 8)
            default: return Caps(mode: 0, max: 24)
            }
        case typeBike: return bike(subType)
        default: return Caps(mode: 0, max: 24)
        }
    }

    /// Bike sub types, V2Handler 0x8802 (4.5.17). The 1.0 box only knows 1 and 18..23, which give the
    /// same values. jadx folds the branches for 23, 25 and 33 ambiguously; the values follow the
    /// assignments made inside each branch.
    private static func bike(_ subType: Int) -> Caps {
        switch subType {
        case 1: return Caps(mode: 0, max: 24)
        case 18, 23: return Caps(mode: 3, max: 24)
        case 19, 20, 22: return Caps(mode: 2, max: 32)
        case 21, 24, 32: return Caps(mode: 3, max: 32)
        case 25: return Caps(mode: 0, max: 24)
        case 33: return Caps(mode: 2, max: 8)
        default: return Caps(mode: 0, max: 24)
        }
    }

    /// DeviceToolsKt.getReadWriteMode(): maps the raw 0x8806 byte 0 to a mode.
    static func readWriteMode(_ raw: Int) -> Int {
        switch raw {
        case 0: return 0
        case 4: return 1
        case 5: return 3
        default: return 2
        }
    }

    static func typeName(_ type: Int) -> UiText {
        switch type {
        case typeRowing: return UiText("type_rowing")
        case typeBike: return UiText("type_bike")
        case typeElliptical: return UiText("type_elliptical")
        case typeTreadmill: return UiText("type_treadmill")
        default: return UiText("type_unknown", type)
        }
    }

    /// Model numbers from EnumDeviceKt.getDeviceSubtypeName() (4.5.17). Only names that survived
    /// decompilation as model numbers; placeholders and descriptive names fall back to "sub type N".
    static func model(_ type: Int, _ subType: Int) -> String? {
        switch (type, subType) {
        case (typeElliptical, 18): return "MEH3205"
        case (typeElliptical, 19): return "MEH3204"
        case (typeElliptical, 20): return "MEH3201"
        case (typeElliptical, 22): return "MEH3206"
        case (typeBike, 19): return "MBH3204"
        case (typeBike, 20): return "MBH3203"
        case (typeBike, 21): return "MBH3205"
        case (typeBike, 22): return "MBH3206"
        case (typeBike, 23): return "MBH3201"
        case (typeBike, 24): return "MBH3208"
        case (typeBike, 25): return "MBH2201"
        case (typeBike, 33): return "MBH3207"
        case (typeRowing, 7): return "MRH3208"
        case (typeRowing, 8): return "MRH3204"
        case (typeRowing, 9): return "MRH1105A"
        case (typeRowing, 10): return "MRH3202"
        case (typeTreadmill, 18): return "MTH0202-5"
        case (typeTreadmill, 19): return "MTH0201"
        case (typeTreadmill, 20): return "MTH0203"
        default: return nil
        }
    }

    /// "Elliptical MEH3204" / "Bike, sub type 18", localised.
    static func describe(_ type: Int, _ subType: Int) -> UiText {
        let name = typeName(type)
        if let modelName = Self.model(type, subType) {
            return UiText("machine_desc_model", name, modelName)
        }
        return UiText("machine_desc_subtype", name, subType)
    }

    static func modeText(_ mode: Int) -> String {
        switch mode {
        case 0: return "mode_0"
        case 1: return "mode_1"
        case 2: return "mode_2"
        case 3: return "mode_3"
        default: return "mode_unknown"
        }
    }
}
