package com.keepgoing.elliptical.model

import android.content.Context

/** Small SharedPreferences wrapper. All values are read on demand so changes apply immediately. */
class AppSettings(context: Context) {
    private val sp = context.getSharedPreferences("settings", Context.MODE_PRIVATE)

    var protocolChoice: ProtocolChoice
        get() = enumOr(sp.getString(KEY_PROTOCOL, null), ProtocolChoice.AUTO)
        set(v) = sp.edit().putString(KEY_PROTOCOL, v.name).apply()

    var ftmsEncoding: FtmsResistanceEncoding
        get() = enumOr(sp.getString(KEY_FTMS_ENC, null), FtmsResistanceEncoding.UINT8_X10)
        set(v) = sp.edit().putString(KEY_FTMS_ENC, v.name).apply()

    /** User weight, sent to HuanTong boards on connect. */
    var userWeightKg: Int
        get() = sp.getInt(KEY_WEIGHT, 89)
        set(v) = sp.edit().putInt(KEY_WEIGHT, v.coerceIn(20, 200)).apply()

    /** Display name shown on the workout summary card. Defaults to the user's Mobi nickname. */
    var nickname: String
        get() = sp.getString(KEY_NICKNAME, DEFAULT_NICKNAME) ?: DEFAULT_NICKNAME
        set(v) = sp.edit().putString(KEY_NICKNAME, v.ifBlank { DEFAULT_NICKNAME }).apply()

    /** Starting weight (kg), shown on the Sport tab. */
    var initialWeightKg: Float
        get() = sp.getFloat(KEY_INIT_WEIGHT, 88.6f)
        set(v) = sp.edit().putFloat(KEY_INIT_WEIGHT, v.coerceIn(20f, 200f)).apply()

    /** Target weight (kg), shown on the Sport tab. */
    var targetWeightKg: Float
        get() = sp.getFloat(KEY_TARGET_WEIGHT, 73f)
        set(v) = sp.edit().putFloat(KEY_TARGET_WEIGHT, v.coerceIn(20f, 200f)).apply()

    /** 0 = use what the machine reports. */
    var maxResistanceOverride: Int
        get() = sp.getInt(KEY_MAX_RES, 0)
        set(v) = sp.edit().putInt(KEY_MAX_RES, v.coerceIn(0, 100)).apply()

    var autoReconnect: Boolean
        get() = sp.getBoolean(KEY_RECONNECT, true)
        set(v) = sp.edit().putBoolean(KEY_RECONNECT, v).apply()

    var lastDeviceAddress: String?
        get() = sp.getString(KEY_LAST_ADDR, null)
        set(v) = sp.edit().putString(KEY_LAST_ADDR, v).apply()

    var lastDeviceName: String?
        get() = sp.getString(KEY_LAST_NAME, null)
        set(v) = sp.edit().putString(KEY_LAST_NAME, v).apply()

    var lastResistance: Int
        get() = sp.getInt(KEY_LAST_RES, 1)
        set(v) = sp.edit().putInt(KEY_LAST_RES, v).apply()

    var calorieAlgorithm: CalorieAlgorithm
        get() = enumOr(sp.getString(KEY_CAL_ALGO, null), CalorieAlgorithm.OFFICIAL_NEW)
        set(v) = sp.edit().putString(KEY_CAL_ALGO, v.name).apply()

    /** Scales formula-based calories (not machine-reported ones). 100 = unchanged. */
    var calorieFactorPercent: Int
        get() = sp.getInt(KEY_CAL_FACTOR, 100)
        set(v) = sp.edit().putInt(KEY_CAL_FACTOR, v.coerceIn(30, 200)).apply()

    /** Seconds without pedalling before the workout pauses itself. 0 = never. Default 60. */
    var autoPauseSec: Int
        get() = sp.getInt(KEY_AUTO_PAUSE, 60)
        set(v) = sp.edit().putInt(KEY_AUTO_PAUSE, v.coerceIn(0, 600)).apply()

    var workoutHistoryJson: String?
        get() = sp.getString(KEY_HISTORY, null)
        set(v) = sp.edit().putString(KEY_HISTORY, v).apply()

    /**
     * Addresses classified as treadmills in an earlier session (spec multi-machine, req 1.1e).
     * After a reconnect the first writes would otherwise be sent before the type is read again.
     */
    val treadmillAddresses: Set<String>
        get() = sp.getStringSet(KEY_TREADMILLS, null).orEmpty()

    fun rememberTreadmill(address: String) {
        if (address in treadmillAddresses) return
        // Never modify the set returned by getStringSet; write a copy.
        sp.edit().putStringSet(KEY_TREADMILLS, treadmillAddresses + address).apply()
    }

    private inline fun <reified T : Enum<T>> enumOr(name: String?, fallback: T): T =
        name?.let { n -> enumValues<T>().firstOrNull { it.name == n } } ?: fallback

    private companion object {
        const val DEFAULT_NICKNAME = "十块腹肌的虎鲸少将"
        const val KEY_PROTOCOL = "protocol_choice"
        const val KEY_FTMS_ENC = "ftms_encoding"
        const val KEY_WEIGHT = "user_weight"
        const val KEY_NICKNAME = "nickname"
        const val KEY_INIT_WEIGHT = "initial_weight"
        const val KEY_TARGET_WEIGHT = "target_weight"
        const val KEY_MAX_RES = "max_resistance_override"
        const val KEY_RECONNECT = "auto_reconnect"
        const val KEY_LAST_ADDR = "last_device_address"
        const val KEY_LAST_NAME = "last_device_name"
        const val KEY_LAST_RES = "last_resistance"
        const val KEY_CAL_ALGO = "calorie_algorithm"
        const val KEY_CAL_FACTOR = "calorie_factor"
        const val KEY_AUTO_PAUSE = "auto_pause_sec"
        const val KEY_HISTORY = "workout_history"
        const val KEY_TREADMILLS = "treadmill_addresses"
    }
}
