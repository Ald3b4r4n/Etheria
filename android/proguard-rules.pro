# O SDL chama estas classes e métodos pelo JNI.
-keep class org.libsdl.app.** { *; }
-keepclasseswithmembernames class * { native <methods>; }
-keep class io.github.ald3b4r4n.etheria.game.Engine { *; }
