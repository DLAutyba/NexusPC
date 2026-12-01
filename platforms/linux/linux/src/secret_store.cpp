#include "secret_store.h"

#ifdef NEXUS_HAVE_LIBSECRET
#include <libsecret/secret.h>
#include <cstring>

namespace nexus {
namespace {

const SecretSchema kNexusPcSchema = {
    "com.nexuspc.Control",
    SECRET_SCHEMA_NONE,
    {
        {"application", SECRET_SCHEMA_ATTRIBUTE_STRING},
        {"purpose", SECRET_SCHEMA_ATTRIBUTE_STRING},
        {nullptr, SECRET_SCHEMA_ATTRIBUTE_STRING}
    }
};

constexpr const char* kApplication = "nexuspc-control";
constexpr const char* kPurpose = "telegram-bot-token";
constexpr const char* kLabel = "NexusPC Control Telegram Bot Token";

std::string ErrorText(const GError* error) {
    if (!error || !error->message || error->message[0] == '\0') {
        return "неизвестная ошибка Secret Service";
    }
    return error->message;
}

} // namespace

bool SecretServiceSupportCompiled() {
    return true;
}

bool ProbeSecretService(std::string& error) {
    GError* gerror = nullptr;
    SecretService* service = secret_service_get_sync(SECRET_SERVICE_NONE, nullptr, &gerror);
    if (!service) {
        error = "Не удалось подключиться к org.freedesktop.secrets: " + ErrorText(gerror);
        if (gerror) g_error_free(gerror);
        return false;
    }
    g_object_unref(service);
    error.clear();
    return true;
}

bool LookupTelegramToken(std::string& token, bool& found, std::string& error) {
    token.clear();
    found = false;
    GError* gerror = nullptr;
    gchar* password = secret_password_lookup_sync(
        &kNexusPcSchema, nullptr, &gerror,
        "application", kApplication,
        "purpose", kPurpose,
        nullptr);

    if (gerror) {
        error = "Не удалось прочитать токен из Secret Service: " + ErrorText(gerror);
        g_error_free(gerror);
        if (password) secret_password_free(password);
        return false;
    }
    if (!password) {
        error.clear();
        return true;
    }

    token.assign(password);
    secret_password_free(password);
    found = true;
    error.clear();
    return true;
}

bool StoreTelegramToken(const std::string& token, std::string& error) {
    if (token.empty()) {
        error = "Пустой Telegram Bot Token нельзя сохранять в Secret Service.";
        return false;
    }

    GError* gerror = nullptr;
    const gboolean stored = secret_password_store_sync(
        &kNexusPcSchema,
        SECRET_COLLECTION_DEFAULT,
        kLabel,
        token.c_str(),
        nullptr,
        &gerror,
        "application", kApplication,
        "purpose", kPurpose,
        nullptr);

    if (!stored) {
        error = "Не удалось записать токен в Secret Service: " + ErrorText(gerror);
        if (gerror) g_error_free(gerror);
        return false;
    }
    if (gerror) {
        // Defensive: the API should not return success alongside an error.
        error = "Secret Service сообщил ошибку после записи: " + ErrorText(gerror);
        g_error_free(gerror);
        return false;
    }

    // The caller may remove the legacy plaintext copy only after a read-back
    // confirms the exact value is present in the keyring.
    std::string verified;
    bool found = false;
    if (!LookupTelegramToken(verified, found, error)) return false;
    if (!found || verified != token) {
        error = "Secret Service не подтвердил сохранение токена при контрольном чтении. Старый файл не изменён.";
        return false;
    }
    error.clear();
    return true;
}

} // namespace nexus

#else

namespace nexus {

bool SecretServiceSupportCompiled() {
    return false;
}

bool ProbeSecretService(std::string& error) {
    error = "Эта сборка создана без libsecret. Установите пакет разработки libsecret и пересоберите NexusPC.";
    return false;
}

bool StoreTelegramToken(const std::string&, std::string& error) {
    error = "Хранение секретов недоступно: NexusPC собран без поддержки libsecret. Открытый текстовый fallback отключён.";
    return false;
}

bool LookupTelegramToken(std::string& token, bool& found, std::string& error) {
    token.clear();
    found = false;
    error = "Чтение секретов недоступно: NexusPC собран без поддержки libsecret. Открытый текстовый fallback отключён.";
    return false;
}

} // namespace nexus

#endif
