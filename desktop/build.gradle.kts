import java.util.Properties
import org.jetbrains.compose.desktop.application.dsl.TargetFormat
import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    id("org.jetbrains.kotlin.jvm")
    alias(libs.plugins.kotlin.compose)
    alias(libs.plugins.compose.multiplatform)
}

val etheriaVersion = rootProject.extra["etheriaVersion"] as String

java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

kotlin {
    compilerOptions { jvmTarget.set(JvmTarget.JVM_17) }
}

// Interface Compose compartilhada com o Android (mesmo código-fonte).
sourceSets["main"].kotlin.srcDir("../ui/src/main/kotlin")

// O pacote de ícones do Material tem 37 MB. O Android já descarta o que não usa (R8); aqui, um .jar
// só com os ícones citados no código entra no lugar dele.
val iconsVersion = "1.7.3"
val allIcons = configurations.create("allIcons") { isTransitive = false }
val usedIcons = tasks.register<Jar>("usedIcons") {
    val sources = files("src/main/kotlin", "../ui/src/main/kotlin").asFileTree.matching { include("**/*.kt") }
    val names = provider {
        sources.flatMap { Regex("""Icons\.((?:AutoMirrored\.)?)Rounded\.(\w+)""").findAll(it.readText()).toList() }
            .map { (if (it.groupValues[1].isEmpty()) "rounded/" else "automirrored/rounded/") + it.groupValues[2] + "Kt" }.toSortedSet()
    }
    inputs.files(sources)
    archiveBaseName.set("material-icons-used")
    destinationDirectory.set(layout.buildDirectory.dir("icons"))
    from({ zipTree(allIcons.singleFile) }) {
        include { it.isDirectory || it.path.removePrefix("androidx/compose/material/icons/").removeSuffix(".class") in names.get() }
    }
    includeEmptyDirs = false
}

dependencies {
    implementation(project(":core"))
    implementation(compose.desktop.currentOs)
    implementation(compose.material3)
    implementation("org.jetbrains.compose.material:material-icons-core:$iconsVersion")
    compileOnly("org.jetbrains.compose.material:material-icons-extended:$iconsVersion")
    allIcons("org.jetbrains.compose.material:material-icons-extended-desktop:$iconsVersion")
    runtimeOnly(files(usedIcons))
    implementation(libs.kotlinx.coroutines.swing)
}

// Arte e fontes compartilhadas com o Android, uma cópia só no repositório.
val sharedResources = tasks.register<Sync>("sharedResources") {
    from(rootProject.file("art")) { include("emblem.png", "about_photo.jpg", "heroes/*.jpg", "story/*.jpg") }
    from(rootProject.file("engine/assets/fonts")) { include("*.ttf") }
    into(layout.buildDirectory.dir("generated/sharedResources"))
}
sourceSets["main"].resources.srcDir(sharedResources)

// ---------------------------------------------------------------------------
// O motor para Windows: CMake e Ninja do Android SDK, glslc do NDK e o g++ do
// MSYS2 (UCRT64), tudo ligado estaticamente num .exe só, com a arte em dois .pack ao lado.
// ---------------------------------------------------------------------------
val sdkDir: File = run {
    val props = Properties()
    rootProject.file("local.properties").takeIf { it.isFile }?.reader()?.use { props.load(it) }
    val path = props.getProperty("sdk.dir") ?: System.getenv("ANDROID_HOME") ?: System.getenv("ANDROID_SDK_ROOT")
    File(path ?: throw GradleException("Android SDK não encontrado (local.properties sdk.dir ou ANDROID_HOME)."))
}
val mingw = File(providers.gradleProperty("etheria.mingw").orElse("C:/msys64/ucrt64").get(), "bin")
val engineBuild = layout.buildDirectory.dir("engine")

val buildEngine = tasks.register("buildEngine") {
    dependsOn(":extractSdl")
    inputs.dir(rootProject.file("engine"))
    inputs.property("version", etheriaVersion)
    outputs.file(engineBuild.map { it.file("etheria-engine.exe") })
    val sdl = rootProject.layout.buildDirectory.dir("deps/src/SDL2-2.32.10")
    doLast {
        if (!File(mingw, "g++.exe").isFile) throw GradleException("g++ não encontrado em $mingw: instale o MSYS2 (mingw-w64-ucrt-x86_64-gcc) ou informe -Petheria.mingw=PASTA.")
        val cmakeBin = sdkDir.resolve("cmake").listFiles().orEmpty().filter { it.resolve("bin/ninja.exe").isFile }.maxByOrNull { it.name }?.resolve("bin")
            ?: throw GradleException("CMake do Android SDK não encontrado em $sdkDir/cmake.")
        val glslc = sdkDir.resolve("ndk").listFiles().orEmpty().map { it.resolve("shader-tools/windows-x86_64/glslc.exe") }.filter { it.isFile }.maxOrNull()
            ?: throw GradleException("glslc não encontrado: instale o NDK em $sdkDir/ndk.")
        val out = engineBuild.get().asFile.apply { mkdirs() }
        fun f(file: File) = file.absolutePath.replace('\\', '/')
        val log = File(out, "build.log")
        log.delete()
        fun run(vararg command: String) {
            val process = ProcessBuilder(*command).redirectErrorStream(true).redirectOutput(ProcessBuilder.Redirect.appendTo(log))
                .apply {
                    val key = environment().keys.firstOrNull { it.equals("PATH", true) } ?: "PATH"
                    environment()[key] = "$mingw;$cmakeBin;${environment()[key]}"
                    environment()["TEMP"] = temporaryDir.absolutePath
                    environment()["TMP"] = temporaryDir.absolutePath
                }.start()
            if (process.waitFor() != 0) throw GradleException("Falha ao compilar o motor:\n" + log.readLines().takeLast(40).joinToString("\n"))
        }
        val cmake = f(cmakeBin.resolve("cmake.exe"))
        run(
            cmake, "-S", f(rootProject.file("engine")), "-B", f(out), "-G", "Ninja", "-DCMAKE_BUILD_TYPE=Release",
            "-DCMAKE_C_COMPILER=${f(mingw.resolve("gcc.exe"))}", "-DCMAKE_CXX_COMPILER=${f(mingw.resolve("g++.exe"))}",
            "-DCMAKE_RC_COMPILER=${f(mingw.resolve("windres.exe"))}", "-DCMAKE_MAKE_PROGRAM=${f(cmakeBin.resolve("ninja.exe"))}",
            "-DGLSLC=${f(glslc)}", "-DSDL2_SOURCE=${f(sdl.get().asFile)}", "-DETHERIA_VERSION=$etheriaVersion",
        )
        run(cmake, "--build", f(out), "--target", "etheria-engine")
    }
}

val runtimeResources = layout.buildDirectory.dir("runtimeResources")
val stageRuntime = tasks.register<Sync>("stageRuntime") {
    into(runtimeResources.map { it.dir("windows") })
    from(buildEngine)
    from(rootProject.file("engine/assets/pack")) // a arte, lida pelo motor ao lado dele
    from(rootProject.file("LICENSE"), rootProject.file("THIRD_PARTY_NOTICES.md"))
}

// Versão do app gerada a partir do Gradle.
val generateVersion = tasks.register("generateVersion") {
    val out = layout.buildDirectory.dir("generated/version")
    val v = etheriaVersion
    inputs.property("version", v)
    outputs.dir(out)
    doLast {
        val f = out.get().file("io/github/ald3b4r4n/etheria/desktop/BuildInfo.kt").asFile
        f.parentFile.mkdirs()
        f.writeText("package io.github.ald3b4r4n.etheria.desktop\n\nobject BuildInfo {\n    const val VERSION = \"$v\"\n}\n")
    }
}
sourceSets["main"].kotlin.srcDir(generateVersion)

compose.desktop {
    application {
        mainClass = "io.github.ald3b4r4n.etheria.desktop.MainKt"
        jvmArgs += listOf("-Xms64m", "-Xmx512m", "-Dfile.encoding=UTF-8", "-Dsun.stdout.encoding=UTF-8")

        nativeDistributions {
            targetFormats(TargetFormat.Exe)
            packageName = "Etheria"
            packageVersion = etheriaVersion
            // Só ASCII: o jpackage grava a descrição no .exe sem UTF-8.
            description = "Etheria"
            vendor = "A&R Software Development"
            copyright = "Copyright 2026 Antonio Rafael. MIT License."
            licenseFile.set(rootProject.file("LICENSE"))
            appResourcesRootDir.set(runtimeResources)
            modules("java.naming", "jdk.unsupported", "java.net.http", "java.prefs", "jdk.crypto.ec")

            windows {
                iconFile.set(rootProject.file("art/etheria.ico"))
                menuGroup = "Etheria"
                menu = true
                shortcut = true
                dirChooser = true
                perUserInstall = true
                // Fixo para que novas versões atualizem a instalação existente.
                upgradeUuid = "d3a4c1b7-52e8-4f0d-9a6e-7b1f0c9e2d48"
            }
        }
    }
}

tasks.matching { it.name in setOf("prepareAppResources", "run", "createDistributable", "packageExe") }.configureEach {
    dependsOn(stageRuntime)
}
// O plugin do Compose não percebe quando só o motor muda: sem isto, reaproveita o pacote antigo.
tasks.matching { it.name in setOf("createDistributableImpl", "packageExe") }.configureEach {
    dependsOn(stageRuntime)
    inputs.dir(runtimeResources)
}

// O pacote portátil: a pasta do aplicativo com o recomplauncher.json no topo.
tasks.register<Zip>("packagePortable") {
    dependsOn("createDistributable")
    from(layout.buildDirectory.dir("compose/binaries/main/app/Etheria"))
    from(rootProject.file("recomplauncher.json"))
    archiveFileName.set("Etheria-v$etheriaVersion-Windows-x64.zip")
    destinationDirectory.set(layout.buildDirectory.dir("portable"))
}
