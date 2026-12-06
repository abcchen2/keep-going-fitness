import Foundation

/// Values decoded from one data frame; nil = not in this frame. Distance, kcal and strokes are the
/// machine's running totals (the workout tracker only adds their increments). Port of Frames.kt.
/// Memberwise initialiser: pass the arguments in declaration order.
struct SportData {
    var cadence: Double? = nil
    var strokeRate: Double? = nil
    var speedKmh: Double? = nil
    var distanceM: Double? = nil
    var kcal: Double? = nil
    var strokes: Double? = nil
    var incline: Double? = nil
    var stepRate: Double? = nil
    var heartRate: Int? = nil
    var elapsedSec: Int? = nil
    var powerW: Int? = nil
    var errorCode: Int? = nil
}

/// Mobi private frame layouts (2.0 and 1.0 boxes); sources in docs/PROTOCOL.en.md §8.
enum MobiFrames {
    /// ToolsKt.getIncline(): bit 7 set means a negative incline, 128 − value.
    static func incline(_ raw: Int) -> Int { raw & 0x80 != 0 ? 128 - raw : raw }

    /// 2.0 box 0x8813, length 9, 11 or 13, big endian:
    ///  [0] speed / 10 km/h, [1] incline, [2] cadence | stroke rate | step rate, [3..4] duration s,
    ///  [5..6] distance m, [7..8] kcal / 10, [9..10] power W (len ≥ 11), [11..12] strokes (len ≥ 13).
    /// Treadmills: distance and kcal × 10 when 0x8803 is 0x18. Other lengths return nil.
    static func v2AllData(_ v: [UInt8], _ family: MachineFamily, treadmillTimes10: Bool) -> SportData? {
        guard v.count == 9 || v.count == 11 || v.count == 13 else { return nil }
        let speed = Double(v[0]) / 10.0
        let third = Double(v[2])
        let duration = v.u16be(3)
        let distance = Double(v.u16be(5))
        let kcal = Double(v.u16be(7)) / 10.0
        switch family {
        case .treadmill:
            let f = treadmillTimes10 ? 10.0 : 1.0
            return SportData(
                speedKmh: speed, distanceM: distance * f, kcal: kcal * f,
                incline: Double(incline(Int(v[1]))), stepRate: third, elapsedSec: duration
            )
        case .rower:
            return SportData(
                strokeRate: third, distanceM: distance, kcal: kcal,
                strokes: v.count >= 13 ? Double(v.u16be(11)) : nil,
                elapsedSec: duration, powerW: v.count >= 11 ? v.u16be(9) : nil
            )
        default:
            return SportData(cadence: third, speedKmh: speed, distanceM: distance, kcal: kcal, elapsedSec: duration)
        }
    }

    /// 1.0 box treadmill status frame `AB 04 …`:
    ///  [7] speed / 10 km/h, [8] incline, [9] heart rate, [10] step rate (folding models, sub type 18),
    ///  [11..12] duration s, [13..14] distance × 10 m, [15..16] kcal, [17] error code, big endian.
    /// A speed above 20 km/h is not trusted (the official app replaces it with 5.0; this app drops it).
    static func v1Treadmill(_ v: [UInt8], folding: Bool) -> SportData? {
        guard v.count >= 11, v[0] == 0xAB, v[1] == 4 else { return nil }
        let speed = Double(v[7]) / 10.0
        return SportData(
            speedKmh: speed <= 20.0 ? speed : nil,
            distanceM: v.count > 14 ? Double(v.u16be(13)) * 10.0 : nil,
            kcal: v.count > 16 ? Double(v.u16be(15)) : nil,
            incline: Double(incline(Int(v[8]))),
            stepRate: folding ? Double(v[10]) : nil,
            heartRate: Int(v[9]),
            elapsedSec: v.count > 12 ? v.u16be(11) : nil,
            errorCode: v.count > 17 ? Int(v[17]) : nil
        )
    }

    /// 2.0 box 0x8814 and 1.0 box `AD hi lo` (BaseHandler.upTreadmillCadence): steps/min = 30000 / interval.
    static func stepRate(_ hi: UInt8, _ lo: UInt8) -> Double? {
        let interval = (Int(hi) << 8) | Int(lo)
        return interval == 0 ? nil : 30_000.0 / Double(interval)
    }
}

/// FTMS data characteristics (Bluetooth SIG Fitness Machine Service 1.0, field order as in the
/// official *DataFlags enums). Little endian. Bit 0 is inverted ("More Data").
enum FtmsData {
    struct Part {
        let size: Int
        let signed: Bool
        let resolution: Double
        let key: String?
    }

    struct Field {
        let bit: Int
        let inverted: Bool
        let parts: [Part]
        var size: Int { parts.reduce(0) { $0 + $1.size } }
    }

    private static func p(_ size: Int, _ key: String? = nil, res: Double = 1.0, signed: Bool = false) -> Part {
        Part(size: size, signed: signed, resolution: res, key: key)
    }

    static let crossTrainer: [Field] = [
        Field(bit: 0, inverted: true, parts: [p(2, "speed", res: 0.01)]),
        Field(bit: 1, inverted: false, parts: [p(2)]),
        Field(bit: 2, inverted: false, parts: [p(3, "distance")]),
        Field(bit: 3, inverted: false, parts: [p(2, "cadence"), p(2)]),
        Field(bit: 4, inverted: false, parts: [p(2)]),
        Field(bit: 5, inverted: false, parts: [p(2), p(2)]),
        Field(bit: 6, inverted: false, parts: [p(2, signed: true), p(2, signed: true)]),
        Field(bit: 7, inverted: false, parts: [p(2, "resistance", res: 0.1, signed: true)]),
        Field(bit: 8, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 9, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 10, inverted: false, parts: [p(2, "energy"), p(2), p(1)]),
        Field(bit: 11, inverted: false, parts: [p(1, "hr")]),
        Field(bit: 12, inverted: false, parts: [p(1)]),
        Field(bit: 13, inverted: false, parts: [p(2, "elapsed")]),
        Field(bit: 14, inverted: false, parts: [p(2)]),
    ]

    static let indoorBike: [Field] = [
        Field(bit: 0, inverted: true, parts: [p(2, "speed", res: 0.01)]),
        Field(bit: 1, inverted: false, parts: [p(2)]),
        Field(bit: 2, inverted: false, parts: [p(2, "cadence", res: 0.5)]),
        Field(bit: 3, inverted: false, parts: [p(2)]),
        Field(bit: 4, inverted: false, parts: [p(3, "distance")]),
        Field(bit: 5, inverted: false, parts: [p(2, "resistance", res: 1.0, signed: true)]),
        Field(bit: 6, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 7, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 8, inverted: false, parts: [p(2, "energy"), p(2), p(1)]),
        Field(bit: 9, inverted: false, parts: [p(1, "hr")]),
        Field(bit: 10, inverted: false, parts: [p(1)]),
        Field(bit: 11, inverted: false, parts: [p(2, "elapsed")]),
        Field(bit: 12, inverted: false, parts: [p(2)]),
    ]

    /// Treadmill Data 0x2ACD.
    static let treadmill: [Field] = [
        Field(bit: 0, inverted: true, parts: [p(2, "speed", res: 0.01)]),
        Field(bit: 1, inverted: false, parts: [p(2)]),
        Field(bit: 2, inverted: false, parts: [p(3, "distance")]),
        Field(bit: 3, inverted: false, parts: [p(2, "incline", res: 0.1, signed: true), p(2, signed: true)]),
        Field(bit: 4, inverted: false, parts: [p(2), p(2)]),
        Field(bit: 5, inverted: false, parts: [p(1)]),
        Field(bit: 6, inverted: false, parts: [p(1)]),
        Field(bit: 7, inverted: false, parts: [p(2, "energy"), p(2), p(1)]),
        Field(bit: 8, inverted: false, parts: [p(1, "hr")]),
        Field(bit: 9, inverted: false, parts: [p(1)]),
        Field(bit: 10, inverted: false, parts: [p(2, "elapsed")]),
        Field(bit: 11, inverted: false, parts: [p(2)]),
        Field(bit: 12, inverted: false, parts: [p(2, signed: true), p(2, signed: true)]),
    ]

    /// Rower Data 0x2AD1.
    static let rower: [Field] = [
        Field(bit: 0, inverted: true, parts: [p(1, "strokeRate", res: 0.5), p(2, "strokes")]),
        Field(bit: 1, inverted: false, parts: [p(1)]),
        Field(bit: 2, inverted: false, parts: [p(3, "distance")]),
        Field(bit: 3, inverted: false, parts: [p(2, "pace")]),
        Field(bit: 4, inverted: false, parts: [p(2)]),
        Field(bit: 5, inverted: false, parts: [p(2, "power", signed: true)]),
        Field(bit: 6, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 7, inverted: false, parts: [p(2, signed: true)]),
        Field(bit: 8, inverted: false, parts: [p(2, "energy"), p(2), p(1)]),
        Field(bit: 9, inverted: false, parts: [p(1, "hr")]),
        Field(bit: 10, inverted: false, parts: [p(1)]),
        Field(bit: 11, inverted: false, parts: [p(2, "elapsed")]),
        Field(bit: 12, inverted: false, parts: [p(2)]),
    ]

    static func present(_ fields: [Field], _ flags: Int) -> [Field] {
        fields.filter { f in
            let set = (flags >> f.bit) & 1 == 1
            return f.inverted ? !set : set
        }
    }

    /// Decodes the fields after a `flagSize`-byte flags field; stops at the first truncated field.
    static func decode(_ v: [UInt8], _ flagSize: Int, _ fields: [Field]) -> [String: Double] {
        var out: [String: Double] = [:]
        var offset = flagSize
        outer: for f in fields {
            for part in f.parts {
                if offset + part.size > v.count { break outer }
                let raw: Int
                switch part.size {
                case 1: raw = part.signed ? Int(Int8(bitPattern: v[offset])) : Int(v[offset])
                case 2: raw = part.signed ? v.s16le(offset) : v.u16le(offset)
                case 3: raw = v.u24le(offset)
                default: raw = 0
                }
                if let key = part.key { out[key] = Double(raw) * part.resolution }
                offset += part.size
            }
        }
        return out
    }

    /// Indoor Bike, Treadmill and Rower Data all use a 2-byte flags field.
    static func parse(_ v: [UInt8], _ fields: [Field]) -> [String: Double] {
        v.count < 2 ? [:] : decode(v, 2, present(fields, v.u16le(0)))
    }
}
