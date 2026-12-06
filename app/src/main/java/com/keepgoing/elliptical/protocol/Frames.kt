package com.keepgoing.elliptical.protocol

import com.keepgoing.elliptical.ble.s16le
import com.keepgoing.elliptical.ble.u
import com.keepgoing.elliptical.ble.u16be
import com.keepgoing.elliptical.ble.u16le
import com.keepgoing.elliptical.ble.u24le
import com.keepgoing.elliptical.model.MachineFamily

/**
 * Values decoded from one data frame; null = not in this frame. Distance, kcal and strokes are the
 * machine's running totals (the workout tracker only adds their increments).
 */
data class SportData(
    val cadence: Double? = null,
    val strokeRate: Double? = null,
    val speedKmh: Double? = null,
    val distanceM: Double? = null,
    val kcal: Double? = null,
    val strokes: Double? = null,
    val incline: Double? = null,
    val stepRate: Double? = null,
    val heartRate: Int? = null,
    val elapsedSec: Int? = null,
    val powerW: Int? = null,
    val errorCode: Int? = null,
)

/**
 * Mobi private frame layouts (2.0 and 1.0 boxes). Pure functions so they can be unit-tested;
 * sources are listed in docs/PROTOCOL.en.md §8. ios/KeepGoing/Protocol/Frames.swift mirrors this file.
 */
object MobiFrames {
    /** ToolsKt.getIncline(): bit 7 set means a negative incline, 128 − value. */
    fun incline(raw: Int): Int = if (raw and 0x80 != 0) 128 - raw else raw

    /**
     * 2.0 box 0x8813 (V2Handler, ALL_DEVICE_DATA_TYPE), length 9, 11 or 13, big endian:
     *  [0] speed / 10 km/h, [1] incline, [2] cadence | stroke rate | step rate, [3..4] duration s,
     *  [5..6] distance m, [7..8] kcal / 10, [9..10] power W (len ≥ 11), [11..12] strokes (len ≥ 13).
     * Treadmills: distance and kcal × 10 when 0x8803 is 0x18 ("is0x18Treadmill").
     * Returns null for any other length (the official app uses 7 and 15 for small equipment).
     */
    fun v2AllData(v: ByteArray, family: MachineFamily, treadmillTimes10: Boolean): SportData? {
        if (v.size != 9 && v.size != 11 && v.size != 13) return null
        val speed = v[0].u() / 10.0
        val third = v[2].u().toDouble()
        val duration = v.u16be(3)
        val distance = v.u16be(5).toDouble()
        val kcal = v.u16be(7) / 10.0
        return when (family) {
            MachineFamily.TREADMILL -> {
                val f = if (treadmillTimes10) 10.0 else 1.0
                SportData(
                    speedKmh = speed,
                    incline = incline(v[1].u()).toDouble(),
                    stepRate = third,
                    elapsedSec = duration,
                    distanceM = distance * f,
                    kcal = kcal * f,
                )
            }
            MachineFamily.ROWER -> SportData(
                strokeRate = third,
                elapsedSec = duration,
                distanceM = distance,
                kcal = kcal,
                powerW = if (v.size >= 11) v.u16be(9) else null,
                strokes = if (v.size >= 13) v.u16be(11).toDouble() else null,
            )
            else -> SportData(
                cadence = third,
                speedKmh = speed,
                elapsedSec = duration,
                distanceM = distance,
                kcal = kcal,
            )
        }
    }

    /**
     * 1.0 box treadmill status frame `AB 04 …` (V1Handler.bleVer0x01DeviceNotifyProcessing):
     *  [7] speed / 10 km/h, [8] incline, [9] heart rate, [10] step rate (folding models, sub type 18),
     *  [11..12] duration s, [13..14] distance × 10 m, [15..16] kcal, [17] error code, big endian.
     * A speed above 20 km/h is not trusted (the official app replaces it with 5.0; this app drops it).
     */
    fun v1Treadmill(v: ByteArray, folding: Boolean): SportData? {
        if (v.size < 11 || v[0].u() != 0xAB || v[1].u() != 4) return null
        val speed = v[7].u() / 10.0
        return SportData(
            speedKmh = speed.takeIf { it <= 20.0 },
            incline = incline(v[8].u()).toDouble(),
            heartRate = v[9].u(),
            stepRate = if (folding) v[10].u().toDouble() else null,
            elapsedSec = if (v.size > 12) v.u16be(11) else null,
            distanceM = if (v.size > 14) v.u16be(13) * 10.0 else null,
            kcal = if (v.size > 16) v.u16be(15).toDouble() else null,
            errorCode = if (v.size > 17) v[17].u() else null,
        )
    }

    /** 2.0 box 0x8814 and 1.0 box `AD hi lo` (BaseHandler.upTreadmillCadence): steps/min = 30000 / interval. */
    fun stepRate(hi: Int, lo: Int): Double? {
        val interval = (hi shl 8) or lo
        return if (interval == 0) null else 30_000.0 / interval
    }
}

/**
 * FTMS data characteristics (Bluetooth SIG Fitness Machine Service 1.0, field order as in the
 * official CrossTrainerDataFlags / IndoorBikeDataFlags / TreadmillDataFlags / RowerDataFlags).
 * Little endian. Bit 0 is inverted ("More Data"): its field is present when the bit is 0.
 */
object FtmsData {
    class Part(val size: Int, val signed: Boolean, val resolution: Double, val key: String?)
    class Field(val bit: Int, val inverted: Boolean, val parts: List<Part>) {
        val size get() = parts.sumOf { it.size }
    }

    private fun p(size: Int, key: String? = null, res: Double = 1.0, signed: Boolean = false) = Part(size, signed, res, key)

    val crossTrainer = listOf(
        Field(0, true, listOf(p(2, "speed", 0.01))),
        Field(1, false, listOf(p(2))),
        Field(2, false, listOf(p(3, "distance"))),
        Field(3, false, listOf(p(2, "cadence"), p(2))),
        Field(4, false, listOf(p(2))),
        Field(5, false, listOf(p(2), p(2))),
        Field(6, false, listOf(p(2, signed = true), p(2, signed = true))),
        Field(7, false, listOf(p(2, "resistance", 0.1, signed = true))),
        Field(8, false, listOf(p(2, signed = true))),
        Field(9, false, listOf(p(2, signed = true))),
        Field(10, false, listOf(p(2, "energy"), p(2), p(1))),
        Field(11, false, listOf(p(1, "hr"))),
        Field(12, false, listOf(p(1))),
        Field(13, false, listOf(p(2, "elapsed"))),
        Field(14, false, listOf(p(2))),
    )

    val indoorBike = listOf(
        Field(0, true, listOf(p(2, "speed", 0.01))),
        Field(1, false, listOf(p(2))),
        Field(2, false, listOf(p(2, "cadence", 0.5))),
        Field(3, false, listOf(p(2))),
        Field(4, false, listOf(p(3, "distance"))),
        Field(5, false, listOf(p(2, "resistance", 1.0, signed = true))),
        Field(6, false, listOf(p(2, signed = true))),
        Field(7, false, listOf(p(2, signed = true))),
        Field(8, false, listOf(p(2, "energy"), p(2), p(1))),
        Field(9, false, listOf(p(1, "hr"))),
        Field(10, false, listOf(p(1))),
        Field(11, false, listOf(p(2, "elapsed"))),
        Field(12, false, listOf(p(2))),
    )

    /** Treadmill Data 0x2ACD. */
    val treadmill = listOf(
        Field(0, true, listOf(p(2, "speed", 0.01))),
        Field(1, false, listOf(p(2))),
        Field(2, false, listOf(p(3, "distance"))),
        Field(3, false, listOf(p(2, "incline", 0.1, signed = true), p(2, signed = true))),
        Field(4, false, listOf(p(2), p(2))),
        Field(5, false, listOf(p(1))),
        Field(6, false, listOf(p(1))),
        Field(7, false, listOf(p(2, "energy"), p(2), p(1))),
        Field(8, false, listOf(p(1, "hr"))),
        Field(9, false, listOf(p(1))),
        Field(10, false, listOf(p(2, "elapsed"))),
        Field(11, false, listOf(p(2))),
        Field(12, false, listOf(p(2, signed = true), p(2, signed = true))),
    )

    /** Rower Data 0x2AD1. */
    val rower = listOf(
        Field(0, true, listOf(p(1, "strokeRate", 0.5), p(2, "strokes"))),
        Field(1, false, listOf(p(1))),
        Field(2, false, listOf(p(3, "distance"))),
        Field(3, false, listOf(p(2, "pace"))),
        Field(4, false, listOf(p(2))),
        Field(5, false, listOf(p(2, "power", signed = true))),
        Field(6, false, listOf(p(2, signed = true))),
        Field(7, false, listOf(p(2, signed = true))),
        Field(8, false, listOf(p(2, "energy"), p(2), p(1))),
        Field(9, false, listOf(p(1, "hr"))),
        Field(10, false, listOf(p(1))),
        Field(11, false, listOf(p(2, "elapsed"))),
        Field(12, false, listOf(p(2))),
    )

    fun present(fields: List<Field>, flags: Int): List<Field> = fields.filter { f ->
        val set = (flags shr f.bit) and 1 == 1
        if (f.inverted) !set else set
    }

    /** Decodes the fields after a [flagSize]-byte flags field; stops at the first truncated field. */
    fun decode(v: ByteArray, flagSize: Int, fields: List<Field>): Map<String, Double> {
        val out = HashMap<String, Double>()
        var offset = flagSize
        loop@ for (f in fields) {
            for (part in f.parts) {
                if (offset + part.size > v.size) break@loop
                val raw = when (part.size) {
                    1 -> if (part.signed) v[offset].toInt() else v[offset].u()
                    2 -> if (part.signed) v.s16le(offset) else v.u16le(offset)
                    3 -> v.u24le(offset)
                    else -> 0
                }
                part.key?.let { out[it] = raw * part.resolution }
                offset += part.size
            }
        }
        return out
    }

    /** Indoor Bike, Treadmill and Rower Data all use a 2-byte flags field. */
    fun parse(v: ByteArray, fields: List<Field>): Map<String, Double> =
        if (v.size < 2) emptyMap() else decode(v, 2, present(fields, v.u16le(0)))
}
