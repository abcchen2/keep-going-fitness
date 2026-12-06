package com.keepgoing.elliptical.ble

/**
 * Decides whether a characteristic write may reach the machine (spec multi-machine, req 1).
 *
 * Mobi treadmills must never be controlled by this app: a stray "start" (2.0 box `04`, FTMS `07`)
 * would start the belt. The gate sits inside [GattLink], below every protocol, so a protocol bug,
 * the raw-write debug tool or a manually forced protocol cannot bypass it.
 *
 *  - PENDING: the machine family is not known yet. Writes are held in order.
 *  - OPEN:    not a treadmill. Writes pass; [open] returns the held ones in their original order.
 *  - CLOSED:  treadmill. Writes are dropped; [close] returns the held ones so their callbacks get `false`.
 *
 * CLOSED is one-way for the connection: [open] after [close] does nothing. [reset] starts a new
 * connection in PENDING. Reads and notification subscriptions are not gated, except the
 * subscription on the FTMS control point 0x2AD9, which is only allowed while OPEN.
 *
 * Plain Kotlin (no Android API) so it can be unit-tested; ios/KeepGoing/Ble/WriteGate.swift mirrors it.
 */
class WriteGate<T> {
    enum class State { PENDING, OPEN, CLOSED }
    enum class Decision { SEND, HOLD, DROP }

    var state: State = State.PENDING
        private set

    private val heldWrites = ArrayList<T>()
    private val reported = HashSet<String>()

    /** Writes waiting for the family to be known, oldest first. */
    val held: List<T> get() = heldWrites

    /** New connection: back to PENDING, nothing held, nothing reported yet. */
    fun reset() {
        state = State.PENDING
        heldWrites.clear()
        reported.clear()
    }

    /** SEND: write it now. HOLD: the gate keeps it until [open] or [close]. DROP: refuse it. */
    fun submit(write: T): Decision = when (state) {
        State.OPEN -> Decision.SEND
        State.CLOSED -> Decision.DROP
        State.PENDING -> {
            heldWrites.add(write)
            Decision.HOLD
        }
    }

    /** PENDING -> OPEN. Returns the held writes in submission order (empty if not PENDING). */
    fun open(): List<T> {
        if (state != State.PENDING) return emptyList()
        state = State.OPEN
        return takeHeld()
    }

    /** Any state -> CLOSED. Returns the held writes, which are now dropped. */
    fun close(): List<T> {
        state = State.CLOSED
        return takeHeld()
    }

    /** Whether a notification/indication subscription on [shortUuid] ("2ad9") may be written. */
    fun allowDescriptor(shortUuid: String): Boolean =
        state == State.OPEN || !shortUuid.equals(FTMS_CONTROL_POINT, ignoreCase = true)

    /** True the first time a write to [shortUuid] is refused in this connection (log it once). */
    fun firstRefusal(shortUuid: String): Boolean = reported.add(shortUuid.lowercase())

    private fun takeHeld(): List<T> {
        val out = heldWrites.toList()
        heldWrites.clear()
        return out
    }

    companion object {
        const val FTMS_CONTROL_POINT = "2ad9"
    }
}
