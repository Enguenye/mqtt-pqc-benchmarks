import json
import re
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
PROJECTS = [ROOT / name for name in ("ESP12E MQTT PQC project", "ESP-32 MQTT PQC tests", "Arduino UNO R4 Wifi")]

class MeasurementContracts(unittest.TestCase):
    def test_same_serialized_fields(self):
        for name in ("experiment_runner.cpp", "mqtt_tls_pubsub.cpp"):
            fields = [re.findall(r'\\"([a-z][a-z0-9_]*)\\":', (p / "src" / name).read_text()) for p in PROJECTS]
            self.assertEqual(fields[0], fields[1], name)
            self.assertEqual(fields[1], fields[2], name)

    def test_fixed_payload_and_equal_length_topics(self):
        topics = []
        for project in PROJECTS:
            source = (project / "src/mqtt_tls_pubsub.cpp").read_text()
            self.assertIn("Measurements::makePayload(payload, sequence_, sentMs)", source)
            self.assertIn("Measurements::padClientId(clientId)", source)
            self.assertIn("memcmp(payload, expected, Measurements::PayloadBytes)", source)
            topics.append(re.search(r'#define MQTT_TOPIC "([^"]+)"', source)[1])
        self.assertEqual(len(set(map(len, topics))), 1)
        self.assertEqual(len(set(topics)), 3)

    def test_lifecycle_and_tls_boundaries(self):
        for project in PROJECTS:
            source = (project / "src/wolfssl_wifi_client.cpp").read_text()
            start = source.index("int WolfsslWifiClient::connectTls")
            body = source[start:]
            self.assertLess(body.index("tlsTiming"), body.index("wolfSSL_CTX_new"))
            self.assertLess(body.index("wolfSSL_UseKeyShare"), body.index("setupTiming.finish"))
            self.assertIn("wolfSSL_free(ssl_)", body)
            self.assertIn("wolfSSL_CTX_free(ctx_)", body)
            mqtt = (project / "src/mqtt_tls_pubsub.cpp").read_text()
            self.assertIn("Measurements::protocolTime(result.mqttConnectTotalUs, result.transportConnectUs)", mqtt)
            self.assertLess(mqtt.index("result.memory = Measurements::endMemory()"), mqtt.index("printResult(result)"))

    def test_diagnostic_flag_and_build_hooks(self):
        for project in PROJECTS:
            config = (project / "platformio.ini").read_text()
            self.assertRegex(config, r"-DMEASUREMENT_DIAGNOSTICS=[01]\b")
            self.assertIn("pre:../measurement_common/prepare.py", config)
            self.assertIn("post:../measurement_common/configure.py", config)

    def test_stack_scan_integration(self):
        source = (ROOT / "measurement_common/src/experiment_measurements.cpp").read_text()
        self.assertNotIn("uxTaskGetStackHighWaterMark(", source)
        self.assertIn("pxTaskGetStackStart(owner)", source)
        self.assertIn("getArduinoLoopTaskStackSize()", source)
        self.assertIn("owner == loopTaskHandle", source)
        self.assertIn("scanStackWatermark(base, state.stackCapacity, sp)", source)
        self.assertIn("freertos_fill_scan_u32_v1", source)
        self.assertIn('stack_measurement_valid', source)
        self.assertIn("ESP.getFreeContStack()", source)
        self.assertIn("state.stackFree = p - reinterpret_cast<uintptr_t>(&__StackLimit)", source)

    def test_all_mqtt_snapshots_merged_after_timing(self):
        expected = ["result.heapBefore", "result.heapAfterConnect", "result.heapAfterSubscribe",
                    "result.heapAfterPublish", "result.heapAfter"]
        for project in PROJECTS:
            source = (project / "src/mqtt_tls_pubsub.cpp").read_text()
            merge = re.search(r"Measurements::includeHeapSnapshots\(result.memory,\s*\{(.*?)\}\);",
                              source, re.S)
            self.assertIsNotNone(merge)
            self.assertEqual([value.strip() for value in merge[1].split(",")], expected)
            self.assertLess(source.index("result.totalUs = elapsedUs(totalStartUs)"), merge.start())
            self.assertLess(source.index("result.memory = Measurements::endMemory()"), merge.start())
            self.assertLess(merge.end(), source.index("printResult(result)"))
        common = (ROOT / "measurement_common/src/experiment_measurements.cpp").read_text()
        body = common.split("void includeHeapSnapshots(", 1)[1].split("String memoryJson", 1)[0]
        self.assertIn("#if MEASUREMENT_DIAGNOSTICS", body)
        self.assertNotIn("freeHeap()", body)
        self.assertIn("includeHeapObservation(available, sample.minimum, sample.events)", body)

    def test_generated_manifests(self):
        for project in PROJECTS:
            for manifest in (project / ".pio").glob("**/measurement-build.json"):
                config = json.loads(manifest.read_text())
                self.assertEqual(config["measurement_schema"], 2)
                self.assertEqual(config["mqtt_payload_b"], 64)
                self.assertTrue(config["liboqs"]["cache_archive_match"])
                header = manifest.with_name("measurement_build_config.h").read_text()
                prefix = json.loads(header.split("#define MEASUREMENT_BUILD_JSON_PREFIX ")[1].strip())
                startup = json.loads(prefix + ',"cpu_hz":48000000,"compiler":"test"}')
                self.assertEqual(startup["board"], config["board"])

if __name__ == "__main__":
    unittest.main()
