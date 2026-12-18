#pragma once
#include <boost/config.hpp>
#include <filesystem>
#include <lmdbxx/lmdb++.h>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <string>
#include <variant>
#include <vector>
#include <utility>

struct JSContext;

namespace notojs {

class TX : public lmdb::txn
{
    using Shared = std::shared_lock<std::shared_mutex>;
    using Unique = std::unique_lock<std::shared_mutex>;
    std::variant<Shared, Unique> lock;
    std::map<std::string, MDB_dbi, std::less<>> pending;

    void release() noexcept;

public:
    explicit TX(MDB_env *, unsigned flags = 0, bool exclusive = true);
    TX(TX &&) noexcept = default;
    ~TX();

    lmdb::dbi open(char const *, unsigned flags = 0);
    void drop(lmdb::dbi &);
    void commit();
    void abort() noexcept;
};

class DB
{
public:
    explicit DB(MDB_env *env)
    : env{env} {}

    explicit DB(JSContext *ctx);

    enum Access { RO, RT, RW, WT };
    enum Namespace { SYS, USR, VAR };

    std::pair<TX, lmdb::dbi> http(Access a = RO) const;
    std::pair<TX, lmdb::dbi> pkgs(Access a = RO) const;

    std::pair<TX, lmdb::dbi> open(Access a, Namespace ns, std::string_view const &, bool exclusive = false) const;
    std::pair<TX, std::vector<lmdb::dbi>> open(Access a, Namespace ns, std::vector<std::string> const &, bool exclusive = false) const;

    MDB_stat stat() const;
    MDB_envinfo info() const;
    void backup(std::filesystem::path const &p) const;

    using Data = std::variant<std::vector<std::uint8_t>, std::error_code>;

    static Data data(JSContext *, std::filesystem::path);
    static Data data(JSContext *, std::filesystem::path, std::variant_alternative_t<0, Data> &&);

protected:
    BOOST_FORCEINLINE DB()
    : env{nullptr} {}

    MDB_env *env;
};

} // namespace notojs
