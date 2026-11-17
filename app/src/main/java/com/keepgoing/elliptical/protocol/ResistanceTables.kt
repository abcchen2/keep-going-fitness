package com.keepgoing.elliptical.protocol

import androidx.annotation.StringRes
import com.keepgoing.elliptical.R
import com.keepgoing.elliptical.model.UiText

/**
 * Resistance capabilities hard-coded in the official app, keyed by the
 * device type / sub type the machine reports (8802 for 2.0 boxes, 0xAB frames for 1.0 boxes).
 *
 * Mode values are the app's ResistanceMode constants:
 * 0 = NO_READ_WRITE, 1 = ONLY_WRITE, 2 = ONLY_READ, 3 = READ_WRITE.
 */
object ResistanceTables {
    const val TYPE_ROWING = 9
    const val TYPE_BIKE = 10
    const val TYPE_ELLIPTICAL = 11
    const val TYPE_TREADMILL = 12

    data class Caps(val mode: Int, val max: Int)

    /** From V2Handler (official app 4.5.17), characteristic 0x8802. */
    fun v2(type: Int, subType: Int): Caps = when (type) {
        TYPE_ELLIPTICAL -> when (subType) {
            1 -> Caps(0, 24)
            17 -> Caps(3, 24)
            18 -> Caps(2, 8)
            19, 20, 21 -> Caps(3, 24)
            22 -> Caps(3, 40)
            else -> Caps(0, 24)
        }
        TYPE_BIKE -> bike(subType)
        TYPE_ROWING -> Caps(0, 24)
        else -> Caps(2, 24)
    }

    /** From V1Handler / BluetoothLeService (official app), 0xAB status frame byte 3/4. */
    fun v1(type: Int, subType: Int): Caps = when (type) {
        TYPE_ELLIPTICAL -> when (subType) {
            1 -> Caps(0, 24)
            17, 19 -> Caps(3, 24)
            18 -> Caps(2, 8)
            else -> Caps(0, 24)
        }
        TYPE_BIKE -> bike(subType)
        else -> Caps(0, 24)
    }

    /**
     * Bike sub types, V2Handler 0x8802 (4.5.17). The 1.0 box (V1Handler) only knows 1 and 18..23,
     * which give the same values. jadx folds the branches for 23, 25 and 33 ambiguously; the
     * values below follow the assignments made inside each branch.
     */
    private fun bike(subType: Int): Caps = when (subType) {
        1 -> Caps(0, 24)
        18, 23 -> Caps(3, 24)
        19, 20, 22 -> Caps(2, 32)
        21, 24, 32 -> Caps(3, 32)
        25 -> Caps(0, 24)
        33 -> Caps(2, 8)
        else -> Caps(0, 24)
    }

    /** DeviceToolsKt.getReadWriteMode(): maps the raw 0x8806 byte 0 to a mode. */
    fun readWriteMode(raw: Int): Int = when (raw) {
        0 -> 0
        4 -> 1
        5 -> 3
        else -> 2
    }

    fun typeName(type: Int): UiText = when (type) {
        TYPE_ROWING -> UiText(R.string.type_rowing)
        TYPE_BIKE -> UiText(R.string.type_bike)
        TYPE_ELLIPTICAL -> UiText(R.string.type_elliptical)
        TYPE_TREADMILL -> UiText(R.string.type_treadmill)
        else -> UiText(R.string.type_unknown, type)
    }

    /**
     * Model numbers from EnumDeviceKt.getDeviceSubtypeName() (4.5.17). Only names that survived
     * decompilation as model numbers; jadx placeholders (f68, f73, …) and descriptive Chinese
     * names fall back to "sub type N".
     */
    fun model(type: Int, subType: Int): String? = when (type) {
        TYPE_ELLIPTICAL -> when (subType) {
            18 -> "MEH3205"
            19 -> "MEH3204"
            20 -> "MEH3201"
            22 -> "MEH3206"
            else -> null
        }
        TYPE_BIKE -> when (subType) {
            19 -> "MBH3204"
            20 -> "MBH3203"
            21 -> "MBH3205"
            22 -> "MBH3206"
            23 -> "MBH3201"
            24 -> "MBH3208"
            25 -> "MBH2201"
            33 -> "MBH3207"
            else -> null
        }
        TYPE_ROWING -> when (subType) {
            7 -> "MRH3208"
            8 -> "MRH3204"
            9 -> "MRH1105A"
            10 -> "MRH3202"
            else -> null
        }
        TYPE_TREADMILL -> when (subType) {
            18 -> "MTH0202-5"
            19 -> "MTH0201"
            20 -> "MTH0203"
            else -> null
        }
        else -> null
    }

    /** "Elliptical MEH3204" / "Bike, sub type 18", localised. */
    fun describe(type: Int, subType: Int): UiText {
        val name = typeName(type)
        val model = model(type, subType)
        return if (model != null) {
            UiText(R.string.machine_desc_model, name, model)
        } else {
            UiText(R.string.machine_desc_subtype, name, subType)
        }
    }

    @StringRes
    fun modeText(mode: Int): Int = when (mode) {
        0 -> R.string.mode_0
        1 -> R.string.mode_1
        2 -> R.string.mode_2
        3 -> R.string.mode_3
        else -> R.string.mode_unknown
    }
}
