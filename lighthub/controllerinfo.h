#pragma once

class Print;
class PubSubClient;

// CLI and JSON use the same compile-time feature selection.
void printBuildOptions(Print &out);

#ifndef NOIP
void writeControllerInfo(Print &out);
bool publishControllerInfo(PubSubClient &mqtt);
#endif
