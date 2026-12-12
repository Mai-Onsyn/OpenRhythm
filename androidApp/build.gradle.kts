import org.jetbrains.kotlin.gradle.dsl.JvmTarget

evaluationDependsOn(":sharedUI")

plugins {
    alias(libs.plugins.compose.compiler)
    alias(libs.plugins.android.application)
}

android {
    namespace = "mai_onsyn.open_rhythm.androidApp"
    compileSdk = 36

    defaultConfig {
        minSdk = 24
        targetSdk = 36

        applicationId = "mai_onsyn.open_rhythm.androidApp"
        versionCode = 1
        versionName = "1.1.1"
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    // jni/binaries/android/<abi>/lib*.so build by jni/build_android.bat
    sourceSets["main"].jniLibs.srcDir(rootProject.file("jni/binaries/android"))
}

kotlin {
    compilerOptions { jvmTarget.set(JvmTarget.JVM_17) }
}

dependencies {
    implementation(project(":sharedUI"))
    implementation(libs.androidx.activityCompose)

    implementation("com.google.accompanist:accompanist-systemuicontroller:0.36.0")
}
