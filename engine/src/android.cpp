// O que o aplicativo Android pede ao motor fora da partida.
#include "game/match.h"

#include <jni.h>
#include <string>

namespace {
std::string str(JNIEnv *env, jstring s)
{
	const char *p = env->GetStringUTFChars(s, nullptr);
	std::string r = p ? p : "";
	if (p) env->ReleaseStringUTFChars(s, p);
	return r;
}
} // namespace

/// Devolve "" se deu certo ou o motivo do erro.
extern "C" JNIEXPORT jstring JNICALL Java_io_github_ald3b4r4n_etheria_game_Engine_exportCatalog(JNIEnv *env, jclass, jstring data, jstring user, jstring out)
{
	std::string error;
	if (!exportCatalog(str(env, data), str(env, user), str(env, out), error) && error.empty()) error = "?";
	return env->NewStringUTF(error.c_str());
}
