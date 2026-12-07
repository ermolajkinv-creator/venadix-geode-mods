package com.geode.launcher

import org.junit.Test
import org.junit.Assert.*
import java.io.File
import java.io.IOException
import java.nio.file.Files

class ProfileTransferTest {
    @Test fun mergeAndPublish() {
        val temp = Files.createTempDirectory("winter-profile").toFile()
        try {
            val old = File(temp,"current")
            val src = File(temp,"Geode")
            fun put(base: File,path: String,value: String) {
                val f = File(base,path); f.parentFile.mkdirs(); f.writeText(value)
            }
            put(old,"save/CCGameManager.dat","old")
            put(old,"save/CCLocalLevels.dat","my levels")
            put(src,"save/CCGameManager.dat","new")
            put(src,"game/geode/mods/sample.geode.disabled","disabled")
            put(src,"save/geode/mods/third.party/saved.json","{}")
            put(src,"game/geode/logs/debug.log","unrelated")
            val picked=ProfileTransfer.scan(DiskNode(src))
            assertTrue(picked.hasAccount); assertFalse(picked.hasLevels);assertEquals(1,picked.mods)
            val plan = ProfileTransfer.overlay(ProfileTransfer.scan(DiskNode(old)),picked)
            val result = ProfileTransfer.copy(plan,File(temp,"profiles"),{}, {})
            assertEquals("new",File(result,"save/CCGameManager.dat").readText())
            assertEquals("my levels",File(result,"save/CCLocalLevels.dat").readText())
            assertEquals("old",File(old,"save/CCGameManager.dat").readText())
            assertTrue(File(result,"game/geode/mods/sample.geode.disabled").isFile)
            assertFalse(File(result,"game/geode/logs").exists())
            assertTrue(File(result,"save/geode/mods/third.party/saved.json").isFile)
            val failRoot=File(temp,"failed")
            val broken=File(src,"save/CCGameManager.dat");broken.delete()
            assertTrue(runCatching { ProfileTransfer.copy(plan,failRoot,{}, {}) }.isFailure)
            assertEquals(0,failRoot.list()!!.size)
        } finally { temp.deleteRecursively() }
    }
}
