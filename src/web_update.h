// Route POST /api/update: Firmware hochladen (Multipart), danach Neustart.
// Nach github_update.h einbinden. Optional ?md5=<Prüfsumme der Datei>, dann wird die Datei vor dem Installieren geprüft.
//   xhUpdateRoute(server, darf, neustart);
// darf(req) prüft die Anmeldung und beantwortet die Anfrage nur, wenn antworten = true ist.
#pragma once
#ifdef ESP32
#include "esp32/web_update.h"
#else
#include <ESPAsyncWebServer.h>
#include <Updater.h>
#include <eboot_command.h>
#include "upload_guard.h"

static XhUpload<UpdaterClass> xhUpload(Update);

typedef bool (*XhUpdateAllowed)(AsyncWebServerRequest *req, bool antworten);
typedef void (*XhUpdateRestart)();

static void xhUpdateRoute(AsyncWebServer &server, XhUpdateAllowed allowed, XhUpdateRestart restart) {
  server.on(
      "/api/update", HTTP_POST,
      [allowed, restart](AsyncWebServerRequest *req) {
        if (!allowed(req, true)) return;
        switch (xhUpload.finish(req)) {
          case XhUpload<UpdaterClass>::OK:
            req->send(200, "application/json", "{\"ok\":true}");
            restart();
            break;
          case XhUpload<UpdaterClass>::BUSY:
            req->send(503, "application/json", "{\"ok\":false,\"busy\":true}");
            break;
          default:
            eboot_command_clear();  // nichts installieren, auch nicht beim nächsten Neustart
            req->send(500, "application/json", "{\"ok\":false}");
        }
      },
      [allowed](AsyncWebServerRequest *req, String, size_t index, uint8_t *data, size_t len, bool final) {
        // ESPAsyncWebServer-esphome 3.4.0 gibt den Puffer (data) bei einem abgebrochenen Upload nicht frei, das kostet
        // jedes Mal 1,5 KB. Nach dem letzten Stück räumt die Bibliothek ihn selbst weg. Version deshalb fest eintragen
        if (!index) req->onDisconnect([req, data]() { free(data); xhUpload.gone(req); });
        if (final) req->onDisconnect([req]() { xhUpload.gone(req); });
        if (!allowed(req, false)) return;
        if (!index) {
          // Die Update-Prüfung belegt fast den ganzen Speicher, nach einem fertigen Upload folgt der Neustart
          if (updState == "checking" || (xhUpload.done && !xhUpload.owner)) return;
          if (!xhUpload.start(req, millis(), (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000)) return;
          if (Update.isRunning() && req->hasParam("md5")) Update.setMD5(req->getParam("md5")->value().c_str());
        }
        xhUpload.data(req, millis(), data, len, final);
      });
}
#endif
