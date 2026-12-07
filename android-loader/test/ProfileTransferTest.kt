package com.geode.launcher

import java.io.File
import java.nio.file.Files

fun main() {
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
            check(picked.hasAccount); check(!picked.hasLevels);check(1 == picked.mods)
            val plan = ProfileTransfer.overlay(ProfileTransfer.scan(DiskNode(old)),picked)
            val result = ProfileTransfer.copy(plan,File(temp,"profiles"),{}, {})
            check("new" == File(result,"save/CCGameManager.dat").readText())
            check("my levels" == File(result,"save/CCLocalLevels.dat").readText())
            check("old" == File(old,"save/CCGameManager.dat").readText())
            check(File(result,"game/geode/mods/sample.geode.disabled").isFile)
            check(!File(result,"game/geode/logs").exists())
            check(File(result,"save/geode/mods/third.party/saved.json").isFile)
            val failRoot=File(temp,"failed")
            val broken=File(src,"save/CCGameManager.dat");broken.delete()
            check(runCatching { ProfileTransfer.copy(plan,failRoot,{}, {}) }.isFailure)
            check(0 == failRoot.list()!!.size)
        } finally { temp.deleteRecursively() }
    }
