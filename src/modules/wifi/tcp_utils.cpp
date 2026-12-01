// TODO: Be able to read bytes from server in background/task
//       so there is no loss of data when inputing
#include "modules/wifi/tcp_utils.h"
#include "core/display.h"
#include "core/wifi/wifi_common.h"

bool inputMode;

void listenTcpPort() {
    if (!wifiConnected) wifiConnectMenu();

    String portNumber = num_keyboard("", 5, "TCP port to listen");
    if (portNumber.length() == 0 || portNumber == "\x1B") {
        displayError("Aucun port fourni, sortie");
        return;
    }
    int portNumberInt = atoi(portNumber.c_str());
    if (portNumberInt == 0) {
        displayError("Port invalide, sortie");
        return;
    }

    WiFiClient tcpClient;
    drawMainBorderWithTitle("ÉCOUTE TCP");
    tft.setTextSize(FP);
    tft.setTextColor(bruceConfig.priColor, bruceConfig.bgColor);

    WiFiServer server(portNumberInt);
    server.begin();

    padprintln("");
    padprint("Listening on:");
    tft.print(WiFi.localIP().toString().c_str());
    tft.println(":" + portNumber);

    for (;;) {
        WiFiClient client = server.accept();

        if (client) {
            Serial.println("Client connecté");
            tft.setCursor(10, tft.getCursorY());
            tft.println("Client connecté");

            while (client.connected()) {
                if (inputMode) {
                    String keyString = keyboard("", 16, "send input data, q=quit");
                    if (keyString == "q" || keyString == "\x1B") {
                        displayError("Fermeture de l'écoute");
                        client.stop();
                        server.stop();
                        return;
                    }
                    inputMode = false;
                    drawMainBorderWithTitle("ÉCOUTE TCP");
                    tft.setTextSize(FP);
                    tft.setTextColor(bruceConfig.priColor, bruceConfig.bgColor);
                    tft.setCursor(10, BORDER_PAD_Y + FM * LH);
                    if (keyString.length() > 0 && keyString != "\x1B") {
                        if (tft.getCursorY() > tftHeight - 3 * LH * FP) {
                            drawMainBorderWithTitle("ÉCOUTE TCP");
                            padprint(keyString);
                        }
                        client.print(keyString);
                        Serial.print(keyString);
                    }
                } else {
                    if (client.available()) {
                        String incomingData = client.readString();
                        if (tft.getCursorY() > tftHeight - 3 * LH * FP) drawMainBorderWithTitle("ÉCOUTE TCP");
                        padprint(incomingData);
                        Serial.print(incomingData);
                    }
                    if (check(SelPress)) { inputMode = true; }
                }
                vTaskDelay(pdMS_TO_TICKS(1));
            }
            client.stop();
            Serial.println("Client déconnecté");
            displayError("Client déconnecté");
        }
        if (check(EscPress)) {
            displayError("Fermeture de l'écoute");
            server.stop();
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

void clientTCP() {
    if (!wifiConnected) wifiConnectMenu();

    String _ip = WiFi.localIP().toString();
    _ip = _ip.substring(0, _ip.lastIndexOf('.')) + ".";

    String serverIP = num_keyboard(_ip, 15, "Enter server IP");
    if (serverIP == "\x1B") return;
    String portString = num_keyboard("", 5, "Enter server Port");
    if (portString == "\x1B") return;
    int portNumber = atoi(portString.c_str());

    if (serverIP.length() == 0 || portNumber == 0) {
        displayError("IP ou port invalide");
        return;
    }

    WiFiClient client;
    drawMainBorderWithTitle("CLIENT TCP");
    tft.setTextSize(FP);
    tft.setTextColor(bruceConfig.priColor, bruceConfig.bgColor);

    padprintln("Connexion à :");
    tft.println(serverIP + ":" + portString);

    if (!client.connect(serverIP.c_str(), portNumber)) {
        displayError("Échec de connexion");
        return;
    }

    padprintln("Connecté !");
    Serial.println("Connected to server");

    while (client.connected()) {
        if (inputMode) {
            String keyString = keyboard("", 16, "send input data");
            inputMode = false;
            drawMainBorderWithTitle("CLIENT TCP");
            tft.setTextSize(FP);
            tft.setTextColor(bruceConfig.priColor, bruceConfig.bgColor);
            tft.setCursor(10, BORDER_PAD_Y + FM * LH);
            if (keyString.length() > 0 && keyString != "\x1B") {
                if (tft.getCursorY() > tftHeight - 3 * LH * FP) drawMainBorderWithTitle("ÉCOUTE TCP");
                padprint(keyString);
                client.print(keyString);
                Serial.print(keyString);
            }
        } else {
            if (client.available()) {
                String incomingData = client.readString();
                if (tft.getCursorY() > tftHeight - 3 * LH * FP) drawMainBorderWithTitle("ÉCOUTE TCP");
                padprint(incomingData);
                Serial.print(incomingData);
            }
            if (check(SelPress)) { inputMode = true; }
        }
        if (check(EscPress)) {
            displayError("Fermeture du client");
            client.stop();
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(1));
    }

    displayError("Connexion fermée.");
    Serial.println("Connexion fermée.");
    client.stop();
}
