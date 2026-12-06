package com.keepgoing.elliptical.ble

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class WriteGateTest {
    private val gate = WriteGate<String>()

    @Test
    fun pendingHoldsWritesAndOpenReleasesThemInOrder() {
        assertEquals(WriteGate.Decision.HOLD, gate.submit("unlock 11 82 07"))
        assertEquals(WriteGate.Decision.HOLD, gate.submit("level 02 01 05"))
        assertEquals(listOf("unlock 11 82 07", "level 02 01 05"), gate.held)

        assertEquals(listOf("unlock 11 82 07", "level 02 01 05"), gate.open())
        assertEquals(WriteGate.State.OPEN, gate.state)
        assertTrue(gate.held.isEmpty())
        assertEquals(WriteGate.Decision.SEND, gate.submit("level 02 02 0C"))
    }

    @Test
    fun closingWhilePendingDropsHeldWrites() {
        gate.submit("start 04")
        gate.submit("level 02 01 08")
        assertEquals(listOf("start 04", "level 02 01 08"), gate.close())
        assertEquals(WriteGate.State.CLOSED, gate.state)
        assertEquals(WriteGate.Decision.DROP, gate.submit("start 04"))
    }

    @Test
    fun closedIsOneWay() {
        gate.open()
        gate.close()
        assertTrue(gate.open().isEmpty())
        assertEquals(WriteGate.State.CLOSED, gate.state)
        assertEquals(WriteGate.Decision.DROP, gate.submit("anything"))
    }

    @Test
    fun lateEvidenceClosesAnOpenGate() {
        gate.open()
        assertEquals(WriteGate.Decision.SEND, gate.submit("07"))
        assertTrue(gate.close().isEmpty())
        assertEquals(WriteGate.Decision.DROP, gate.submit("07"))
    }

    @Test
    fun resetStartsANewConnectionPending() {
        gate.submit("old")
        gate.close()
        gate.firstRefusal("880f")
        gate.reset()
        assertEquals(WriteGate.State.PENDING, gate.state)
        assertTrue(gate.held.isEmpty())
        assertTrue(gate.firstRefusal("880f"))
    }

    @Test
    fun controlPointSubscriptionOnlyWhenOpen() {
        assertFalse(gate.allowDescriptor("2ad9"))
        assertTrue(gate.allowDescriptor("2acd"))
        gate.open()
        assertTrue(gate.allowDescriptor("2AD9"))
        gate.close()
        assertFalse(gate.allowDescriptor("2ad9"))
        assertTrue(gate.allowDescriptor("8813"))
    }

    @Test
    fun refusalIsReportedOncePerCharacteristic() {
        assertTrue(gate.firstRefusal("880f"))
        assertFalse(gate.firstRefusal("880F"))
        assertTrue(gate.firstRefusal("88ff"))
    }
}
