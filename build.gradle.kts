import java.net.URI
import java.security.MessageDigest

// AGP 9 traz Kotlin integrado para o módulo Android; o KGP do classpath atende
// os módulos JVM (core e desktop) e mantém todos no mesmo compilador.
buildscript {
    repositories {
        google()
        mavenCentral()
    }
    dependencies {
        classpath(libs.kotlin.gradle.plugin)
    }
}

plugins {
    alias(libs.plugins.android.application) apply false
    alias(libs.plugins.kotlin.compose) apply false
    alias(libs.plugins.compose.multiplatform) apply false
}

// Versão única do projeto (Windows e Android). Sobrescreva com -Petheria.version=1.2.3
val etheriaVersion: String = providers.gradleProperty("etheria.version").get()
allprojects {
    extra["etheriaVersion"] = etheriaVersion
}

// O código do SDL2, baixado uma vez e conferido pelo SHA-256: o motor o compila junto.
val sdlName = "SDL2-2.32.10"
val sdlUrl = "https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/$sdlName.tar.gz"
val sdlSha256 = "5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165"
val sdlArchive = layout.buildDirectory.file("deps/$sdlName.tar.gz")

val downloadSdl = tasks.register("downloadSdl") {
    outputs.file(sdlArchive)
    doLast {
        val file = sdlArchive.get().asFile
        fun sha() = MessageDigest.getInstance("SHA-256").digest(file.readBytes()).joinToString("") { "%02x".format(it) }
        if (!file.isFile || sha() != sdlSha256) {
            file.parentFile.mkdirs()
            logger.lifecycle("Baixando $sdlName")
            URI(sdlUrl).toURL().openStream().use { input -> file.outputStream().use { input.copyTo(it) } }
        }
        if (sha() != sdlSha256) {
            file.delete()
            throw GradleException("SHA-256 do $sdlName não confere")
        }
    }
}

tasks.register<Sync>("extractSdl") {
    dependsOn(downloadSdl)
    from(tarTree(resources.gzip(sdlArchive))) {
        // Testes, projetos de outras IDEs e exemplos não são usados.
        exclude("*/test/**", "*/Xcode/**", "*/Xcode-iOS/**", "*/VisualC*/**", "*/docs/**")
    }
    into(layout.buildDirectory.dir("deps/src"))
}
