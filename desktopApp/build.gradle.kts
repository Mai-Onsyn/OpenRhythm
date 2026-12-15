import org.jetbrains.compose.desktop.application.dsl.TargetFormat

plugins {
    alias(libs.plugins.compose.compiler)
    alias(libs.plugins.compose.multiplatform)
    alias(libs.plugins.kotlin.jvm)
}

dependencies {
    implementation(project(":sharedUI"))
    implementation("net.java.dev.jna:jna-platform:5.19.0")
}

compose.desktop {
    application {
        mainClass = "MainKt"

        nativeDistributions {
            targetFormats(TargetFormat.Dmg, TargetFormat.Msi, TargetFormat.Deb)
            packageName = "OpenRhythm"
            packageVersion = "1.1.1"

            // jni/binaries 下的 windows-x64 / macos-arm64 / linux-x64 与插件的 target id 同名，
            // 打包时只同步当前平台的那一个子目录，落地到 <app>/app/resources/
            appResourcesRootDir.set(rootProject.layout.projectDirectory.dir("jni/binaries"))

            linux {
                iconFile.set(project.file("appIcons/OpenRhythm.png"))
            }
            windows {
                iconFile.set(project.file("appIcons/OpenRhythm.ico"))
                modules("jdk.unsupported")
            }
            macOS {
                iconFile.set(project.file("appIcons/OpenRhythm.icns"))
                bundleID = "mai-onsyn.open-rhythm.desktopApp"
            }
        }

        jvmArgs(
            "-Dfile.encoding=UTF-8",
            "-XX:+UseZGC",
            "-Xms128m",
            "-XX:MaxRAMPercentage=80.0",
            "--enable-native-access=ALL-UNNAMED",
//            "-Xlog:gc",
            "-XX:+ExplicitGCInvokesConcurrent",
            "-XX:ZUncommitDelay=20",
            "-XX:SoftMaxHeapSize=1536m"
        )

        buildTypes.release.proguard {
            isEnabled = false//org.gradle.internal.os.OperatingSystem.current().isWindows
            version = "7.9.1"
            configurationFiles.from("proguard.txt")
            obfuscate = false  // 混淆
            optimize = true    // 优化
        }
    }
}

kotlin {
    sourceSets {
        getByName("test") {
            dependencies {
                implementation(kotlin("test"))
            }
        }
    }
}

tasks.register("cleanPackagedDir") {
    description = "Simplify the size of JVM target files packaged through the createReleaseDistributable task"

    val fontDir = project.rootProject.file("desktopApp/build/compose/binaries/main-release/app/OpenRhythm/runtime/lib/fonts")
    doLast {
        if (fontDir.exists()) {
            fontDir.listFiles()?.forEach { file ->
                if (!(file ?: return@forEach).exists()) return@forEach

                val ext = file.extension
                if (ext == "ttf" || ext == "otf") file.delete()
            }
        }
    }
}

tasks.configureEach {
    when (name) {
        "createReleaseDistributable" -> finalizedBy("cleanPackagedDir")
    }
}
