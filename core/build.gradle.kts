import org.jetbrains.kotlin.gradle.dsl.JvmTarget

plugins {
    id("org.jetbrains.kotlin.jvm")
    `java-library`
}

java {
    sourceCompatibility = JavaVersion.VERSION_17
    targetCompatibility = JavaVersion.VERSION_17
}

kotlin {
    compilerOptions { jvmTarget.set(JvmTarget.JVM_17) }
}

// A tradução dos textos do jogo e a tabela dos heróis, as mesmas que o motor embute.
sourceSets.main { resources.srcDirs(rootProject.file("i18n"), rootProject.file("shared")) }

dependencies {
    api(libs.kotlinx.coroutines.core)
    testImplementation(libs.junit)
    testImplementation(libs.kotlin.test.junit)
}

tasks.test {
    // Com uma cópia do jogo à mão, os testes também conferem a campanha de verdade.
    listOf("etheria.game", "etheria.catalog", "etheria.bot").forEach { k -> providers.gradleProperty(k).orNull?.let { systemProperty(k, it) } }
    testLogging {
        events("passed", "failed", "skipped")
        exceptionFormat = org.gradle.api.tasks.testing.logging.TestExceptionFormat.FULL
    }
}
