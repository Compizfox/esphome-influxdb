#include <algorithm>
#include <cmath>
#include <string>

#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "influxdb_writer.h"

#ifdef USE_LOGGER
#include "esphome/components/logger/logger.h"
#endif

namespace esphome {
namespace influxdb {

static const char *TAG = "influxdb_jab";

void InfluxDBWriter::setup() {
	ESP_LOGCONFIG(TAG, "Setting up InfluxDB Writer...");

	std::vector<EntityBase *> objs;
	for (auto fun : this->setup_callbacks)
		objs.push_back(fun());

	this->service_url = this->server + "/write?db=" + this->database;

	this->request_ = new http_request::HttpRequestArduino();
	this->request_->setup();

	http_request::Header header;
	header.name = "Content-Type";
	header.value = "text/plain";
	this->headers.push_back(header);

	if (!this->username.empty() && !this->password.empty()) {
		header.name = "u";
		header.value = this->username;
		this->headers.push_back(header);

		header.name = "p";
		header.value = this->password;
		this->headers.push_back(header);
	}

	this->request_->set_useragent("ESPHome InfluxDB Bot");
	this->request_->set_timeout(this->send_timeout);

	if (this->publish_all) {
#ifdef USE_BINARY_SENSOR
		for (auto *obj : App.get_binary_sensors()) {
			if (!obj->is_internal() &&
				std::none_of(objs.begin(), objs.end(), [obj](EntityBase *o) { return o == obj; })) {
				obj->add_on_state_callback([this, obj](bool state) {
					char object_id[OBJECT_ID_MAX_LEN];
					obj->get_object_id_to(object_id);
					this->on_sensor_update(obj, object_id, this->tags, state);
				});
			}
		}
#endif

#ifdef USE_SENSOR
		for (auto *obj : App.get_sensors()) {
			if (!obj->is_internal() &&
				std::none_of(objs.begin(), objs.end(), [obj](EntityBase *o) { return o == obj; })) {
				obj->add_on_state_callback([this, obj](float state) {
					char object_id[OBJECT_ID_MAX_LEN];
					obj->get_object_id_to(object_id);
					this->on_sensor_update(obj, object_id, this->tags, state);
				});
			}
		}
#endif

#ifdef USE_TEXT_SENSOR
		for (auto *obj : App.get_text_sensors()) {
			if (!obj->is_internal() &&
				std::none_of(objs.begin(), objs.end(), [obj](EntityBase *o) { return o == obj; })) {
				obj->add_on_state_callback([this, obj](std::string state) {
					char object_id[OBJECT_ID_MAX_LEN];
					obj->get_object_id_to(object_id);
					this->on_sensor_update(obj, object_id, this->tags, state);
				});
			}
		}
#endif
	}
}

void InfluxDBWriter::write(std::string field, std::string tags, const std::string value, bool is_string) {
	std::string line = this->measurement + tags + " " + field + "=" + (is_string ? ("\"" + value + "\"") : value);

	this->request_->post(this->service_url, line, this->headers);

	ESP_LOGD(TAG, "InfluxDB packet: %s", line.c_str());
}

void InfluxDBWriter::dump_config() {
	ESP_LOGCONFIG(TAG, "InfluxDB Writer:");
	ESP_LOGCONFIG(TAG, "  Address: %s", this->server.c_str());
	ESP_LOGCONFIG(TAG, "  Database: %s", this->database.c_str());
}

#ifdef USE_BINARY_SENSOR
void InfluxDBWriter::on_sensor_update(binary_sensor::BinarySensor *obj, std::string measurement, std::string tags,
									  bool state) {
	this->write(measurement, tags, state ? "t" : "f", false);
}
#endif

#ifdef USE_SENSOR
void InfluxDBWriter::on_sensor_update(sensor::Sensor *obj, std::string measurement, std::string tags, float state) {
	if (!std::isnan(state))
		this->write(measurement, tags, std::to_string(state), false);
}
#endif

#ifdef USE_TEXT_SENSOR
void InfluxDBWriter::on_sensor_update(text_sensor::TextSensor *obj, std::string measurement, std::string tags,
									  std::string state) {
	this->write(measurement, tags, state, true);
}
#endif

} // namespace influxdb
} // namespace esphome