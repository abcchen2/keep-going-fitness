import Foundation

enum WriteGateState { case pending, open, closed }
enum WriteGateDecision { case send, hold, drop }

/// Short UUID of the FTMS control point, whose subscription is only allowed while the gate is open.
private let gateControlPoint = "2ad9"

/// Decides whether a characteristic write may reach the machine (spec multi-machine, req 1).
/// Port of app/.../ble/WriteGate.kt; no CoreBluetooth dependency.
///
/// Mobi treadmills must never be controlled by this app: a stray "start" (2.0 box `04`, FTMS `07`)
/// would start the belt. The gate sits inside GattLink, below every protocol.
///  - pending: the machine family is not known yet. Writes are held in order.
///  - open:    not a treadmill. Writes pass; `open()` returns the held ones in their original order.
///  - closed:  treadmill. Writes are dropped; `close()` returns the held ones so their callbacks get false.
/// closed is one-way for the connection; `reset()` starts a new connection in pending.
final class WriteGate<T> {
    private(set) var state: WriteGateState = .pending
    /// Writes waiting for the family to be known, oldest first.
    private(set) var held: [T] = []
    private var reported: Set<String> = []

    /// New connection: back to pending, nothing held, nothing reported yet.
    func reset() {
        state = .pending
        held.removeAll()
        reported.removeAll()
    }

    /// send: write it now. hold: the gate keeps it until open() or close(). drop: refuse it.
    func submit(_ write: T) -> WriteGateDecision {
        switch state {
        case .open:
            return .send
        case .closed:
            return .drop
        case .pending:
            held.append(write)
            return .hold
        }
    }

    /// pending -> open. Returns the held writes in submission order (empty if not pending).
    func open() -> [T] {
        guard state == .pending else { return [] }
        state = .open
        return takeHeld()
    }

    /// Any state -> closed. Returns the held writes, which are now dropped.
    func close() -> [T] {
        state = .closed
        return takeHeld()
    }

    /// Whether a notification/indication subscription on `shortUuid` ("2ad9") may be written.
    func allowDescriptor(_ shortUuid: String) -> Bool {
        state == .open || shortUuid.lowercased() != gateControlPoint
    }

    /// True the first time a write to `key` is refused in this connection (log it once).
    func firstRefusal(_ key: String) -> Bool {
        reported.insert(key.lowercased()).inserted
    }

    private func takeHeld() -> [T] {
        let out = held
        held.removeAll()
        return out
    }
}
