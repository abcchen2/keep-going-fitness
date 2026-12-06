package com.keepgoing.elliptical.model

import com.keepgoing.elliptical.protocol.ResistanceTables
import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class MachineFamilyTest {
    @Test
    fun fromTypeCode() {
        assertEquals(MachineFamily.ROWER, MachineFamily.fromType(9))
        assertEquals(MachineFamily.BIKE, MachineFamily.fromType(10))
        assertEquals(MachineFamily.ELLIPTICAL, MachineFamily.fromType(11))
        assertEquals(MachineFamily.TREADMILL, MachineFamily.fromType(12))
        assertEquals(MachineFamily.UNKNOWN, MachineFamily.fromType(16))
        assertEquals(MachineFamily.UNKNOWN, MachineFamily.fromType(null))
    }

    @Test
    fun readOnlyStateIsATreadmillWhateverTheType() {
        val s = MachineState(machineType = 11, readOnly = true)
        assertEquals(MachineFamily.TREADMILL, s.family)
        assertFalse(s.resistanceControllable)
    }

    @Test
    fun onlyEllipticalsBikesAndUnknownAreControllable() {
        assertTrue(MachineState(machineType = 11).resistanceControllable)
        assertTrue(MachineState(machineType = 10).resistanceControllable)
        assertTrue(MachineState().resistanceControllable)
        assertFalse(MachineState(machineType = 9).resistanceControllable)
        assertFalse(MachineState(machineType = 12).resistanceControllable)
    }

    @Test
    fun bikeTableFrom4517() {
        assertEquals(ResistanceTables.Caps(3, 32), ResistanceTables.v2(10, 24))
        assertEquals(ResistanceTables.Caps(0, 24), ResistanceTables.v2(10, 25))
        assertEquals(ResistanceTables.Caps(3, 32), ResistanceTables.v2(10, 32))
        assertEquals(ResistanceTables.Caps(2, 8), ResistanceTables.v2(10, 33))
        assertEquals(ResistanceTables.Caps(3, 24), ResistanceTables.v2(10, 23))
        assertEquals(ResistanceTables.Caps(0, 24), ResistanceTables.v2(10, 99))
    }

    @Test
    fun oldHistoryRecordsAreEllipticals() {
        val r = WorkoutRecord(0, 60, 100.0, 5.0, 60.0, 8.0, null, null)
        assertEquals(MachineFamily.ELLIPTICAL, r.family)
    }
}
