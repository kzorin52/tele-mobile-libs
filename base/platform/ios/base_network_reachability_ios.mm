// This file is part of Desktop App Toolkit,
// a set of libraries for developing nice desktop applications.
//
// For license and copyright information please follow this link:
// https://github.com/desktop-app/legal/blob/master/LEGAL
//
#include "base/platform/base_platform_network_reachability.h"

#include "base/weak_ptr.h"

#include <crl/crl_on_main.h>

#include <Network/Network.h>

namespace base::Platform {
namespace {

class PathReachability final
	: public NetworkReachability
	, public base::has_weak_ptr {
public:
	PathReachability();
	~PathReachability();

	rpl::producer<bool> availableValue() const override;

private:
	const nw_path_monitor_t _monitor;
	rpl::variable<bool> _available = true;

};

PathReachability::PathReachability() : _monitor(nw_path_monitor_create()) {
	const auto weak = base::make_weak(this);
	nw_path_monitor_set_queue(_monitor, dispatch_get_main_queue());
	nw_path_monitor_set_update_handler(_monitor, ^(nw_path_t path) {
		const auto available = (nw_path_get_status(path)
			!= nw_path_status_unsatisfied);
		crl::on_main(weak, [=] {
			_available = available;
		});
	});
	nw_path_monitor_start(_monitor);
}

PathReachability::~PathReachability() {
	nw_path_monitor_cancel(_monitor);
	nw_release(_monitor);
}

rpl::producer<bool> PathReachability::availableValue() const {
	return _available.value();
}

} // namespace

std::unique_ptr<NetworkReachability> NetworkReachability::Create() {
	return std::make_unique<PathReachability>();
}

} // namespace base::Platform
