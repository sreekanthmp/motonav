package com.motonav.prototype

import android.content.Context

/**
 * A safety limit on how many routes the app requests per day. Google's Navigation SDK is billed per destination, so a
 * stuck button, a test loop or a shared APK cannot run up a bill past this many starts. The count resets when the
 * phone's date changes. It counts simulated routes too, because I could not confirm that Google does not bill them.
 *
 * This is a guard inside the app only. The real cap is the daily quota you set in Google Cloud, which also protects
 * against a leaked key.
 */
class NavQuota(
    private val store: Store,
    private val today: () -> String,
    val dailyLimit: Int = DEFAULT_DAILY_LIMIT,
) {
    interface Store {
        fun day(): String?
        fun count(): Int
        fun put(day: String, count: Int)
    }

    fun usedToday(): Int = if (store.day() == today()) store.count() else 0

    fun remaining(): Int = (dailyLimit - usedToday()).coerceAtLeast(0)

    /** Counts one route request and returns true, or returns false (counting nothing) when today's limit is used up. */
    fun tryUse(): Boolean {
        val used = usedToday()
        if (used >= dailyLimit) return false
        store.put(today(), used + 1)
        return true
    }

    companion object {
        const val DEFAULT_DAILY_LIMIT = 50

        fun forApp(context: Context): NavQuota {
            val prefs = context.applicationContext.getSharedPreferences("motonav_quota", Context.MODE_PRIVATE)
            val store = object : Store {
                override fun day(): String? = prefs.getString("day", null)
                override fun count(): Int = prefs.getInt("count", 0)
                override fun put(day: String, count: Int) {
                    prefs.edit().putString("day", day).putInt("count", count).apply()
                }
            }
            return NavQuota(store, { java.time.LocalDate.now().toString() })
        }
    }
}
