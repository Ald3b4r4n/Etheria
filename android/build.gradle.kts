import java.util.Properties

plugins {
    alias(libs.plugins.android.application)
    alias(libs.plugins.kotlin.compose)
}

val etheriaVersion = rootProject.extra["etheriaVersion"] as String
// 1.2.3 -> 10203
val etheriaVersionCode = etheriaVersion.split('.').map { it.takeWhile(Char::isDigit).toIntOrNull() ?: 0 }
    .let { (it.getOrElse(0) { 0 } * 10000) + (it.getOrElse(1) { 0 } * 100) + it.getOrElse(2) { 0 } }

val sdlDir = rootProject.layout.buildDirectory.dir("deps/src/SDL2-2.32.10").get().asFile

// A camada Java do SDL2 (org.libsdl.app).
val sdlJava = tasks.register<Sync>("sdlJava") {
    dependsOn(":extractSdl")
    from(File(sdlDir, "android-project/app/src/main/java")) { include("org/libsdl/**") }
    into(layout.buildDirectory.dir("generated/sdlJava"))
}

// Assinatura: keystore.properties na raiz (fora do Git) ou variáveis de ambiente.
val keystorePropsFile = rootProject.file("keystore.properties")
val keystoreProps = Properties().apply {
    if (keystorePropsFile.isFile) keystorePropsFile.inputStream().use { load(it) }
}
val envKeystore = System.getenv("ETHERIA_KEYSTORE_PATH")

android {
    namespace = "io.github.ald3b4r4n.etheria"
    compileSdk {
        version = release(37)
    }
    ndkVersion = "28.2.13676358"

    defaultConfig {
        applicationId = "io.github.ald3b4r4n.etheria"
        minSdk = 29
        targetSdk = 36
        versionCode = etheriaVersionCode
        versionName = etheriaVersion
        ndk { abiFilters += listOf("arm64-v8a") }
        externalNativeBuild {
            cmake {
                targets += listOf("main", "SDL2")
                arguments += listOf(
                    "-DANDROID_STL=c++_static",
                    "-DCMAKE_BUILD_TYPE=Release",
                    "-DSDL2_SOURCE=${sdlDir.absolutePath.replace('\\', '/')}",
                    "-DETHERIA_VERSION=$etheriaVersion",
                )
            }
        }
    }

    externalNativeBuild {
        cmake {
            path = file("../engine/CMakeLists.txt")
            version = "3.31.6"
        }
    }

    androidResources {
        localeFilters += listOf("pt-rBR", "es", "en")
    }

    sourceSets {
        getByName("main") {
            // Interface Compose compartilhada com o Windows (mesmo código-fonte).
            kotlin.directories.add("../ui/src/main/kotlin")
            java.directories.add(sdlJava.get().destinationDir.path)
        }
    }

    signingConfigs {
        if (keystorePropsFile.isFile) {
            create("release") {
                storeFile = rootProject.file(keystoreProps.getProperty("storeFile"))
                storePassword = keystoreProps.getProperty("storePassword")
                keyAlias = keystoreProps.getProperty("keyAlias")
                keyPassword = keystoreProps.getProperty("keyPassword")
            }
        } else if (!envKeystore.isNullOrBlank()) {
            create("release") {
                storeFile = file(envKeystore)
                storePassword = System.getenv("ETHERIA_KEYSTORE_PASSWORD")
                keyAlias = System.getenv("ETHERIA_KEY_ALIAS")
                keyPassword = System.getenv("ETHERIA_KEY_PASSWORD")
            }
        }
    }

    buildTypes {
        release {
            signingConfig = signingConfigs.findByName("release")
            isMinifyEnabled = true
            isShrinkResources = true
            proguardFiles(getDefaultProguardFile("proguard-android-optimize.txt"), "proguard-rules.pro")
        }
    }

    compileOptions {
        sourceCompatibility = JavaVersion.VERSION_17
        targetCompatibility = JavaVersion.VERSION_17
    }

    buildFeatures {
        compose = true
        buildConfig = true
    }

    packaging {
        jniLibs { useLegacyPackaging = true }
        resources { excludes += "/META-INF/{AL2.0,LGPL2.1}" }
    }

    lint {
        checkReleaseBuilds = false
    }
}

kotlin {
    compilerOptions {
        jvmTarget.set(org.jetbrains.kotlin.gradle.dsl.JvmTarget.JVM_17)
    }
}

base {
    archivesName.set("Etheria-$etheriaVersion")
}

// Arte e fontes compartilhadas com o Windows, uma cópia só no repositório.
val sharedAssets = tasks.register<Sync>("sharedAssets") {
    from(rootProject.file("art")) { include("emblem.png", "about_photo.jpg", "heroes/*.jpg", "story/*.jpg") }
    from(rootProject.file("engine/assets/fonts")) { include("*.ttf") }
    into(layout.buildDirectory.dir("generated/sharedAssets"))
}
android.sourceSets.getByName("main").assets.directories.add(sharedAssets.get().destinationDir.path)

tasks.matching { it.name.startsWith("configureCMake") || it.name.startsWith("buildCMake") }.configureEach {
    dependsOn(":extractSdl")
}
tasks.matching { it.name.startsWith("compile") || it.name.startsWith("merge") || it.name.startsWith("generate") || it.name.startsWith("lint") }.configureEach {
    dependsOn(sdlJava, sharedAssets)
}

dependencies {
    implementation(project(":core"))
    implementation(platform(libs.androidx.compose.bom))
    implementation(libs.androidx.compose.ui)
    implementation(libs.androidx.compose.foundation)
    implementation(libs.androidx.compose.material3)
    implementation(libs.androidx.compose.material.icons.extended)
    implementation(libs.androidx.activity.compose)
    implementation(libs.androidx.lifecycle.runtime.compose)
    implementation(libs.androidx.core)
    implementation(libs.kotlinx.coroutines.android)
}
