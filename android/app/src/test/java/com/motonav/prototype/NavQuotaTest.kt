package com.motonav.prototype

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertTrue
import org.junit.Test

class NavQuotaTest {

    private class MemStore : NavQuota.Store {
        var d: String? = null
        var c = 0
        override fun day() = d
        override fun count() = c
        override fun put(day: String, count: Int) {
            d = day
            c = count
        }
    }

    @Test
    fun allowsUpToTheLimitThenRefuses() {
        val q = NavQuota(MemStore(), { "2026-12-18" }, dailyLimit = 3)
        assertTrue(q.tryUse())
        assertTrue(q.tryUse())
        assertTrue(q.tryUse())
        assertFalse(q.tryUse())
        assertFalse(q.tryUse())
        assertEquals(3, q.usedToday())
        assertEquals(0, q.remaining())
    }

    @Test
    fun aRefusalCountsNothing() {
        val q = NavQuota(MemStore(), { "2026-12-18" }, dailyLimit = 1)
        assertTrue(q.tryUse())
        assertFalse(q.tryUse())
        assertEquals(1, q.usedToday())
    }

    @Test
    fun resetsWhenTheDateChanges() {
        var day = "2026-12-18"
        val q = NavQuota(MemStore(), { day }, dailyLimit = 2)
        assertTrue(q.tryUse())
        assertTrue(q.tryUse())
        assertFalse(q.tryUse())
        day = "2026-12-19"
        assertEquals(0, q.usedToday())
        assertEquals(2, q.remaining())
        assertTrue(q.tryUse())
        assertEquals(1, q.usedToday())
    }

    @Test
    fun remainingCountsDown() {
        val q = NavQuota(MemStore(), { "2026-12-18" }, dailyLimit = 5)
        assertEquals(5, q.remaining())
        q.tryUse()
        q.tryUse()
        assertEquals(3, q.remaining())
    }

    @Test
    fun defaultLimitIsFifty() {
        assertEquals(50, NavQuota(MemStore(), { "2026-12-18" }).dailyLimit)
    }
}
