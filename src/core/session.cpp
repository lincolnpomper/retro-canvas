#include "companion.hpp"
#include <algorithm>

namespace companion {
SessionReader::SessionReader(Reader &source, SessionEvidence evidence)
    : source_(source), evidence_(std::move(evidence)) {
    if (evidence_.profile.empty() || evidence_.basename.empty() ||
        evidence_.core_ids.empty() || !evidence_.channel_alive)
        throw std::invalid_argument("incomplete session evidence");
}

void SessionReader::check_channel() {
    if (invalid_) throw Unavailable("session invalidated; restart the session");
    if (!evidence_.channel_alive()) {
        invalid_ = true;
        throw Unavailable("session process or communication channel lost; restart the session");
    }
}

Status SessionReader::status() {
    check_channel();
    try {
        auto result = source_.status();
        if (result.state != "PLAYING" && result.state != "PAUSED") {
            if (established_) invalid_ = true;
            throw Unavailable(established_ ? "content changed; restart the session" : "waiting for session content");
        }
        auto comma = result.identity.find(',');
        const auto core = result.identity.substr(0, comma);
        if (comma == std::string::npos || result.identity.substr(comma + 1) != evidence_.basename ||
            std::find(evidence_.core_ids.begin(), evidence_.core_ids.end(), core) == evidence_.core_ids.end() ||
            (established_ && result.identity != identity_)) {
            invalid_ = true;
            throw Unavailable("content or core changed; restart the session");
        }
        identity_ = result.identity;
        established_ = true;
        check_channel();
        return result;
    } catch (const ProtocolError &) {
        // The socket can bind before the game is ready. Retry only before the
        // first complete sample; after that tolerate isolated timeouts but
        // require a restart after repeated failures.
        if (committed_ && ++consecutive_failures_ >= 3) invalid_ = true;
        throw;
    }
}

std::string SessionReader::session_profile() const {
    return established_ && !invalid_ ? evidence_.profile : std::string{};
}

void SessionReader::confirm_sample() {
    check_channel();
    if (!established_) throw Unavailable("session content is not verified");
    committed_ = true;
    consecutive_failures_ = 0;
}

Blocks SessionReader::regions(const Regions &ranges) {
    check_channel();
    if (!established_) throw Unavailable("session content is not verified");
    try {
        auto result = source_.regions(ranges);
        check_channel();
        return result;
    } catch (const ProtocolError &) {
        if (committed_ && ++consecutive_failures_ >= 3) invalid_ = true;
        throw;
    } catch (...) {
        if (committed_) invalid_ = true;
        throw;
    }
}
} // namespace companion
