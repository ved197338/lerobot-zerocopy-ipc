#include <pybind11/pybind11.h>
#include <pybind11/numpy.h>
#include <pybind11/stl.h>

#include "lerobot/ipc/publisher.hpp"
#include "lerobot/ipc/subscriber.hpp"
#include "lerobot/ipc/channel_manager.hpp"
#include "lerobot/ipc/types.hpp"
#include "lerobot/ipc/stats.hpp"
#include "lerobot/ipc/error.hpp"

namespace py = pybind11;
using namespace lerobot::ipc;

struct SubscriberSlotRef {
    std::shared_ptr<Subscriber> subscriber;
    uint32_t slot_index;
};

PYBIND11_MODULE(_lerobot_ipc_cpp, m) {
    m.doc() = "Zero-Copy POSIX Shared Memory IPC Library for Hugging Face LeRobot";

    py::enum_<OverwritePolicy>(m, "OverwritePolicy")
        .value("OVERWRITE_OLDEST", OverwritePolicy::OVERWRITE_OLDEST)
        .value("BLOCK_PRODUCER", OverwritePolicy::BLOCK_PRODUCER)
        .value("REJECT_WRITE", OverwritePolicy::REJECT_WRITE)
        .export_values();

    py::enum_<SensorDataType>(m, "SensorDataType")
        .value("UNKNOWN", SensorDataType::UNKNOWN)
        .value("RGB_8U", SensorDataType::RGB_8U)
        .value("RGB_16U", SensorDataType::RGB_16U)
        .value("DEPTH_32F", SensorDataType::DEPTH_32F)
        .value("TACTILE_GRID_32F", SensorDataType::TACTILE_GRID_32F)
        .value("IMU_TELEMETRY", SensorDataType::IMU_TELEMETRY)
        .value("POINT_CLOUD_32F", SensorDataType::POINT_CLOUD_32F)
        .value("RAW_BYTES", SensorDataType::RAW_BYTES)
        .export_values();

    py::class_<FrameMetadata>(m, "FrameMetadata")
        .def(py::init<>())
        .def_readwrite("timestamp_ns", &FrameMetadata::timestamp_ns)
        .def_readwrite("sequence_id", &FrameMetadata::sequence_id)
        .def_readwrite("width", &FrameMetadata::width)
        .def_readwrite("height", &FrameMetadata::height)
        .def_readwrite("channels", &FrameMetadata::channels)
        .def_readwrite("bytes_per_element", &FrameMetadata::bytes_per_element)
        .def_readwrite("data_type", &FrameMetadata::data_type)
        .def_readwrite("payload_bytes", &FrameMetadata::payload_bytes)
        .def_readwrite("slot_index", &FrameMetadata::slot_index);

    py::class_<StreamMetrics>(m, "StreamMetrics")
        .def_readonly("total_frames_published", &StreamMetrics::total_frames_published)
        .def_readonly("total_frames_read", &StreamMetrics::total_frames_read)
        .def_readonly("total_frames_dropped", &StreamMetrics::total_frames_dropped)
        .def_readonly("fps", &StreamMetrics::fps)
        .def_readonly("bandwidth_mbps", &StreamMetrics::bandwidth_mbps)
        .def_readonly("avg_latency_us", &StreamMetrics::avg_latency_us)
        .def_readonly("total_bytes_transferred", &StreamMetrics::total_bytes_transferred);

    py::register_exception<IPCException>(m, "IPCException");
    py::register_exception<SharedMemoryException>(m, "SharedMemoryException");
    py::register_exception<LockFreeBufferException>(m, "LockFreeBufferException");
    py::register_exception<TimeoutException>(m, "TimeoutException");

    py::class_<Publisher, std::shared_ptr<Publisher>>(m, "Publisher")
        .def(py::init<const std::string&, uint32_t, OverwritePolicy>(),
             py::arg("channel_name"),
             py::arg("num_slots") = DEFAULT_NUM_SLOTS,
             py::arg("policy") = OverwritePolicy::OVERWRITE_OLDEST)
        .def("get_write_buffer", [](Publisher& self, uint32_t width, uint32_t height, uint32_t channels, SensorDataType type, uint32_t timeout_ms) {
            FrameMetadata meta{};
            meta.width = width;
            meta.height = height;
            meta.channels = channels;
            meta.data_type = static_cast<uint32_t>(type);

            uint8_t* ptr = self.GetAvailableWritePtr(meta, timeout_ms);

            std::vector<ssize_t> shape;
            std::vector<ssize_t> strides;

            if (channels > 1) {
                shape = {static_cast<ssize_t>(height), static_cast<ssize_t>(width), static_cast<ssize_t>(channels)};
                strides = {static_cast<ssize_t>(width * channels), static_cast<ssize_t>(channels), 1};
            } else {
                shape = {static_cast<ssize_t>(height), static_cast<ssize_t>(width)};
                strides = {static_cast<ssize_t>(width), 1};
            }

            py::buffer_info buf_info(
                ptr,
                sizeof(uint8_t),
                py::format_descriptor<uint8_t>::format(),
                shape.size(),
                shape,
                strides
            );

            py::capsule dummy_capsule(ptr, [](void*) {});
            return py::array_t<uint8_t>(buf_info, dummy_capsule);
        }, py::arg("width"), py::arg("height"), py::arg("channels") = 3, py::arg("type") = SensorDataType::RGB_8U, py::arg("timeout_ms") = 1000)
        .def("commit_write", [](Publisher& self, size_t bytes_written, uint64_t timestamp_ns) {
            if (timestamp_ns == 0) {
                self.CommitWrite(bytes_written);
            } else {
                self.CommitWrite(bytes_written, timestamp_ns);
            }
        }, py::arg("bytes_written"), py::arg("timestamp_ns") = 0)
        .def("channel_name", &Publisher::channel_name)
        .def("num_slots", &Publisher::num_slots)
        .def("get_metrics", &Publisher::get_metrics);

    py::class_<Subscriber, std::shared_ptr<Subscriber>>(m, "Subscriber")
        .def(py::init<const std::string&, uint32_t>(),
             py::arg("channel_name"),
             py::arg("timeout_ms") = 5000)
        .def("acquire_frame", [](std::shared_ptr<Subscriber> self, uint32_t timeout_ms) -> py::object {
            FrameMetadata meta{};
            const uint8_t* ptr = nullptr;

            {
                py::gil_scoped_release release;
                ptr = self->AcquireReadPtr(meta, timeout_ms);
            }

            if (!ptr) {
                return py::none();
            }

            SubscriberSlotRef* ref = new SubscriberSlotRef{self, meta.slot_index};

            py::capsule free_slot_capsule(ref, [](void* p) {
                SubscriberSlotRef* r = static_cast<SubscriberSlotRef*>(p);
                if (r && r->subscriber) {
                    r->subscriber->ReleaseReadPtr(r->slot_index);
                }
                delete r;
            });

            std::vector<ssize_t> shape;
            std::vector<ssize_t> strides;

            if (meta.height > 0 && meta.width > 0) {
                if (meta.channels > 1) {
                    shape = {static_cast<ssize_t>(meta.height), static_cast<ssize_t>(meta.width), static_cast<ssize_t>(meta.channels)};
                    strides = {static_cast<ssize_t>(meta.width * meta.channels), static_cast<ssize_t>(meta.channels), 1};
                } else {
                    shape = {static_cast<ssize_t>(meta.height), static_cast<ssize_t>(meta.width)};
                    strides = {static_cast<ssize_t>(meta.width), 1};
                }
            } else {
                shape = {static_cast<ssize_t>(meta.payload_bytes)};
                strides = {1};
            }

            py::buffer_info buf_info(
                const_cast<uint8_t*>(ptr),
                sizeof(uint8_t),
                py::format_descriptor<uint8_t>::format(),
                shape.size(),
                shape,
                strides
            );

            py::array_t<uint8_t> arr(buf_info, free_slot_capsule);

            py::dict res;
            res["metadata"] = meta;
            res["data"] = arr;
            return res;
        }, py::arg("timeout_ms") = 1000)
        .def("release_frame", static_cast<void (Subscriber::*)(uint32_t)>(&Subscriber::ReleaseReadPtr))
        .def("channel_name", &Subscriber::channel_name)
        .def("get_metrics", &Subscriber::get_metrics);
}
