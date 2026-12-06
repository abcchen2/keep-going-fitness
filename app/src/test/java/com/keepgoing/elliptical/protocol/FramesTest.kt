package com.keepgoing.elliptical.protocol

import com.keepgoing.elliptical.ble.bytesOf
import com.keepgoing.elliptical.model.MachineFamily
import org.junit.Assert.assertEquals
import org.junit.Assert.assertNull
import org.junit.Test

/** Frames are built from the layouts documented in docs/PROTOCOL.en.md §8. */
class FramesTest {
    private val eps = 1e-9

    // ------------------------------------------------------------------ 2.0 box 0x8813

    @Test
    fun v2RowerFrameWithStrokes() {
        // spm 26, 125 s, 640 m, 41.2 kcal, 135 W, 312 strokes
        val v = bytesOf(0x00, 0x00, 26, 0x00, 125, 0x02, 0x80, 0x01, 0x9C, 0x00, 135, 0x01, 0x38)
        val d = MobiFrames.v2AllData(v, MachineFamily.ROWER, treadmillTimes10 = false)!!
        assertEquals(26.0, d.strokeRate!!, eps)
        assertNull(d.cadence)
        assertEquals(125, d.elapsedSec)
        assertEquals(640.0, d.distanceM!!, eps)
        assertEquals(41.2, d.kcal!!, eps)
        assertEquals(135, d.powerW)
        assertEquals(312.0, d.strokes!!, eps)
    }

    @Test
    fun v2RowerFrameWithoutStrokes() {
        val v = bytesOf(0x00, 0x00, 22, 0x00, 10, 0x00, 50, 0x00, 30, 0x00, 90)
        val d = MobiFrames.v2AllData(v, MachineFamily.ROWER, false)!!
        assertEquals(90, d.powerW)
        assertNull(d.strokes)
    }

    @Test
    fun v2TreadmillFrame() {
        // 6.5 km/h, incline 0x82 = -2, 120 steps/min, 300 s, 512 m, 25.6 kcal
        val v = bytesOf(65, 0x82, 120, 0x01, 0x2C, 0x02, 0x00, 0x01, 0x00)
        val d = MobiFrames.v2AllData(v, MachineFamily.TREADMILL, treadmillTimes10 = false)!!
        assertEquals(6.5, d.speedKmh!!, eps)
        assertEquals(-2.0, d.incline!!, eps)
        assertEquals(120.0, d.stepRate!!, eps)
        assertNull("byte 2 is not cadence on a treadmill", d.cadence)
        assertEquals(300, d.elapsedSec)
        assertEquals(512.0, d.distanceM!!, eps)
        assertEquals(25.6, d.kcal!!, eps)
    }

    @Test
    fun v2Treadmill0x18ScalesDistanceAndKcal() {
        val v = bytesOf(50, 0x03, 110, 0x00, 60, 0x00, 51, 0x00, 15)
        val d = MobiFrames.v2AllData(v, MachineFamily.TREADMILL, treadmillTimes10 = true)!!
        assertEquals(3.0, d.incline!!, eps)
        assertEquals(510.0, d.distanceM!!, eps)
        assertEquals(15.0, d.kcal!!, eps)
    }

    @Test
    fun v2EllipticalFrameIsUnchanged() {
        val v = bytesOf(56, 0x00, 60, 0x00, 30, 0x00, 100, 0x00, 45)
        val d = MobiFrames.v2AllData(v, MachineFamily.ELLIPTICAL, false)!!
        assertEquals(60.0, d.cadence!!, eps)
        assertEquals(5.6, d.speedKmh!!, eps)
        assertEquals(100.0, d.distanceM!!, eps)
        assertEquals(4.5, d.kcal!!, eps)
        assertNull(d.strokeRate)
    }

    @Test
    fun v2OtherLengthsAreRejected() {
        assertNull(MobiFrames.v2AllData(ByteArray(7), MachineFamily.ELLIPTICAL, false))
        assertNull(MobiFrames.v2AllData(ByteArray(15), MachineFamily.TREADMILL, false))
    }

    @Test
    fun inclineSignBit() {
        assertEquals(5, MobiFrames.incline(5))
        assertEquals(-1, MobiFrames.incline(0x81))
        assertEquals(0, MobiFrames.incline(0x80))
    }

    @Test
    fun stepRateFromInterval() {
        assertEquals(120.0, MobiFrames.stepRate(0x00, 250)!!, eps)
        assertNull(MobiFrames.stepRate(0, 0))
    }

    // ------------------------------------------------------------------ 1.0 box treadmill

    @Test
    fun v1TreadmillFrame() {
        // AB 04 st 0C 12 bb xx | 7.2 km/h, incline 2, HR 98, 130 steps, 600 s, 120 × 10 m, 55 kcal, error 0
        val v = bytesOf(0xAB, 0x04, 0x01, 0x0C, 0x12, 80, 0x00, 72, 2, 98, 130, 0x02, 0x58, 0x00, 120, 0x00, 55, 0)
        val d = MobiFrames.v1Treadmill(v, folding = true)!!
        assertEquals(7.2, d.speedKmh!!, eps)
        assertEquals(2.0, d.incline!!, eps)
        assertEquals(98, d.heartRate)
        assertEquals(130.0, d.stepRate!!, eps)
        assertEquals(600, d.elapsedSec)
        assertEquals(1200.0, d.distanceM!!, eps)
        assertEquals(55.0, d.kcal!!, eps)
        assertEquals(0, d.errorCode)
    }

    @Test
    fun v1TreadmillStepRateOnlyOnFoldingModels() {
        val v = bytesOf(0xAB, 0x04, 0x01, 0x0C, 0x13, 80, 0x00, 30, 0, 0, 99, 0x00, 0x10)
        val d = MobiFrames.v1Treadmill(v, folding = false)!!
        assertNull(d.stepRate)
        assertNull("frame too short for distance", d.distanceM)
    }

    @Test
    fun v1TreadmillImplausibleSpeedIsDropped() {
        val v = bytesOf(0xAB, 0x04, 0x01, 0x0C, 0x12, 80, 0x00, 250, 0, 0, 0)
        assertNull(MobiFrames.v1Treadmill(v, folding = true)!!.speedKmh)
    }

    @Test
    fun v1NonStatusFrameIsNotATreadmillFrame() {
        assertNull(MobiFrames.v1Treadmill(bytesOf(0xAB, 0x03, 0, 0, 0, 0, 0, 0, 0, 0, 0), folding = false))
    }

    // ------------------------------------------------------------------ FTMS

    @Test
    fun ftmsRowerData() {
        // flags 0x022C: bit0 = 0 (stroke rate + count present), bit2 distance, bit3 pace, bit5 power, bit9 HR
        // stroke rate 52 × 0.5 = 26, strokes 300, distance 1500 m, pace 120 s, power 150 W, HR 110
        val v = bytesOf(0x2C, 0x02, 52, 0x2C, 0x01, 0xDC, 0x05, 0x00, 120, 0x00, 150, 0x00, 110)
        val m = FtmsData.parse(v, FtmsData.rower)
        assertEquals(26.0, m["strokeRate"]!!, eps)
        assertEquals(300.0, m["strokes"]!!, eps)
        assertEquals(1500.0, m["distance"]!!, eps)
        assertEquals(120.0, m["pace"]!!, eps)
        assertEquals(150.0, m["power"]!!, eps)
        assertEquals(110.0, m["hr"]!!, eps)
    }

    @Test
    fun ftmsRowerMoreDataBitHidesStrokeFields() {
        // bit0 = 1: no stroke rate / count; bit2 distance only
        val v = bytesOf(0x05, 0x00, 0x10, 0x00, 0x00)
        val m = FtmsData.parse(v, FtmsData.rower)
        assertNull(m["strokeRate"])
        assertEquals(16.0, m["distance"]!!, eps)
    }

    @Test
    fun ftmsTreadmillData() {
        // flags 0x018C: bit0 = 0 speed, bit2 distance, bit3 incline + ramp, bit7 energy, bit8 HR
        // 8.50 km/h, 2000 m, incline 1.5 %, ramp 0, 120 kcal, 140 bpm
        val v = bytesOf(
            0x8C, 0x01,
            0x52, 0x03,
            0xD0, 0x07, 0x00,
            0x0F, 0x00, 0x00, 0x00,
            0x78, 0x00, 0xFF, 0xFF, 0xFF,
            140,
        )
        val m = FtmsData.parse(v, FtmsData.treadmill)
        assertEquals(8.5, m["speed"]!!, eps)
        assertEquals(2000.0, m["distance"]!!, eps)
        assertEquals(1.5, m["incline"]!!, eps)
        assertEquals(120.0, m["energy"]!!, eps)
        assertEquals(140.0, m["hr"]!!, eps)
    }

    @Test
    fun ftmsNegativeIncline() {
        val v = bytesOf(0x09, 0x00, 0xF6, 0xFF, 0x00, 0x00)
        assertEquals(-1.0, FtmsData.parse(v, FtmsData.treadmill)["incline"]!!, eps)
    }

    @Test
    fun ftmsTruncatedFrameKeepsCompleteFields() {
        // speed present, distance declared but cut off
        val v = bytesOf(0x04, 0x00, 0x10, 0x01, 0x05)
        val m = FtmsData.parse(v, FtmsData.treadmill)
        assertEquals(2.72, m["speed"]!!, eps)
        assertNull(m["distance"])
    }

    @Test
    fun ftmsIndoorBikeCadenceResolution() {
        val v = bytesOf(0x04, 0x00, 0x00, 0x00, 0xA0, 0x00)
        assertEquals(80.0, FtmsData.parse(v, FtmsData.indoorBike)["cadence"]!!, eps)
    }
}
