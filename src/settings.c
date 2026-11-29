#include "settings.h"

#include <kaihen.h>
#include <stdio.h>
#include <string.h>

static bool fail(char *error, size_t error_size, const char *what, Result rc) {
    if (error && error_size)
        snprintf(error, error_size, "%s failed (0x%08x)", what, (unsigned)rc);
    return false;
}

void settings_init(Settings *settings) {
    memset(settings, 0, sizeof(*settings));
}

void settings_close(Settings *settings) {
    settings_end_write(settings);
    if (settings->have_get) serviceClose(&settings->get);
    if (settings->have_hen) serviceClose(&settings->hen);
    settings_init(settings);
}

bool settings_open(Settings *settings, char *error, size_t error_size) {
    settings_close(settings);

    Result rc = kaihenGetRoSession(&settings->ro);
    if (R_FAILED(rc))
        return fail(error, error_size, "hbloader ldr:ro override", rc);

    rc = kaihenOpenHomebrewSession(&settings->ro, &settings->hen);
    if (R_FAILED(rc))
        return fail(error, error_size, "open kaiHEN session", rc);
    settings->have_hen = true;

    HenStatus status;
    memset(&status, 0, sizeof(status));
    rc = henGetStatus(&settings->hen, &status);
    if (R_FAILED(rc)) {
        settings_close(settings);
        return fail(error, error_size, "read kaiHEN status", rc);
    }
    settings->protocol = status.protocol_version;
    // Only the settings/status APIs are used, and their commands have been
    // stable since protocol 7. Accept newer HEN protocols instead of
    // rejecting them; a missing API still returns a clear IPC error.
    if (status.protocol_version < 7) {
        if (error && error_size)
            snprintf(error, error_size,
                     "kaiHEN protocol %u is too old; this app needs protocol 7 or newer (kaiHEN 20261127.1+).",
                     (unsigned)status.protocol_version);
        settings_close(settings);
        return false;
    }
    if (R_FAILED(status.initialization_result)) {
        settings_close(settings);
        return fail(error, error_size, "kaiHEN startup", status.initialization_result);
    }

    // Reads use a normal set:sys session. libounce already honors hbloader's
    // sm: override; without one, open the service through HEN's SM proxy.
    if (smGetServiceOverride(smEncodeName("sm:")) != INVALID_HANDLE) {
        rc = smGetService(&settings->get, "set");
        if (R_FAILED(rc)) {
            settings_close(settings);
            return fail(error, error_size, "open set:sys", rc);
        }
    } else {
        Handle sm = INVALID_HANDLE;
        rc = henGetServiceManager(&settings->hen, &sm);
        if (R_FAILED(rc)) {
            settings_close(settings);
            return fail(error, error_size, "open kaiHEN SM proxy", rc);
        }

        Service proxy;
        serviceCreate(&proxy, sm);
        const SmServiceName name = smEncodeName("set");
        Handle set = INVALID_HANDLE;
        rc = serviceDispatchIn(&proxy, 1, name,
                               .out_handle_attrs = {SfOutHandleAttr_HipcMove},
                               .out_handles = &set);
        serviceClose(&proxy);
        if (R_FAILED(rc)) {
            settings_close(settings);
            return fail(error, error_size, "open set:sys through kaiHEN", rc);
        }
        if (set == INVALID_HANDLE) {
            settings_close(settings);
            if (error && error_size) snprintf(error, error_size, "kaiHEN returned an invalid set:sys handle");
            return false;
        }
        serviceCreate(&settings->get, set);
    }
    settings->have_get = true;
    settings->ready = true;
    return true;
}

bool settings_read(Settings *settings, Pair *pair, char *error, size_t error_size) {
    if (!settings->ready) {
        if (error && error_size) snprintf(error, error_size, "settings are not open");
        return false;
    }

    uint64_t language = 0;
    Result rc = serviceDispatchOut(&settings->get, 0, language);
    if (R_FAILED(rc))
        return fail(error, error_size, "read LanguageCode", rc);

    uint32_t region = 0;
    rc = serviceDispatchOut(&settings->get, 4, region);
    if (R_FAILED(rc))
        return fail(error, error_size, "read RegionCode", rc);

    uint8_t bytes[8];
    memcpy(bytes, &language, sizeof(bytes));
    memset(pair->language, 0, sizeof(pair->language));
    for (size_t i = 0; i < sizeof(bytes) && bytes[i]; ++i)
        pair->language[i] = (char)bytes[i];
    pair->region = region;
    return true;
}

bool settings_begin_write(Settings *settings, char *error, size_t error_size) {
    settings_end_write(settings);
    if (!settings->ready || !settings->have_hen) {
        if (error && error_size) snprintf(error, error_size, "settings are not open");
        return false;
    }

    // One fresh set:sys clone per apply transaction.
    Handle handle = INVALID_HANDLE;
    Result rc = henGetSettingsSession(&settings->hen, &handle);
    if (R_FAILED(rc))
        return fail(error, error_size, "open set:sys writer", rc);
    if (handle == INVALID_HANDLE) {
        if (error && error_size) snprintf(error, error_size, "kaiHEN returned an invalid writer session");
        return false;
    }
    serviceCreate(&settings->writer, handle);
    settings->have_writer = true;
    return true;
}

void settings_end_write(Settings *settings) {
    if (settings->have_writer) serviceClose(&settings->writer);
    settings->have_writer = false;
}

static bool write_command(Settings *settings, uint32_t command,
                          const void *data, size_t size,
                          char *error, size_t error_size) {
    if (!settings->ready || !settings->have_writer) {
        if (error && error_size) snprintf(error, error_size, "set:sys writer is not open");
        return false;
    }

    Result rc;
    if (size == 8) {
        uint64_t value;
        memcpy(&value, data, sizeof(value));
        rc = serviceDispatchIn(&settings->writer, command, value);
    } else {
        uint32_t value;
        memcpy(&value, data, sizeof(value));
        rc = serviceDispatchIn(&settings->writer, command, value);
    }

    if (R_FAILED(rc))
        return fail(error, error_size,
                    command == 57 ? "write RegionCode" : "write LanguageCode", rc);
    return true;
}

bool settings_write_region(Settings *settings, uint32_t region,
                           char *error, size_t error_size) {
    if (region > 6) {
        if (error && error_size) snprintf(error, error_size, "region is outside 0..6");
        return false;
    }
    return write_command(settings, 57, &region, sizeof(region), error, error_size);
}

bool settings_write_language(Settings *settings, const char *language,
                             char *error, size_t error_size) {
    const size_t length = language ? strlen(language) : 0;
    if (length < 2 || length > 8) {
        if (error && error_size) snprintf(error, error_size, "invalid language code length");
        return false;
    }
    for (size_t i = 0; i < length; ++i) {
        const char c = language[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
              (c >= '0' && c <= '9') || c == '-')) {
            if (error && error_size) snprintf(error, error_size, "invalid language code");
            return false;
        }
    }

    uint8_t bytes[8] = {0};
    memcpy(bytes, language, length);
    uint64_t value;
    memcpy(&value, bytes, sizeof(value));
    return write_command(settings, 0, &value, sizeof(value), error, error_size);
}
