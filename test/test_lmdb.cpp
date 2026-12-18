#include <boost/test/unit_test.hpp>
#include <notojs/config.hpp>
#include <notojs/folder.hpp>
#include <notodb.hpp>
#include <chrono>
#include <cstdlib>
#include <future>
#include <iostream>
#include <sys/wait.h>
#include <unistd.h>

namespace {

using namespace std::chrono_literals;
using notojs::DB;

struct Directory
{
    std::filesystem::path path;

    Directory()
    {
        char directory[] = "lmdb-test-XXXXXX";
        if(!mkdtemp(directory)) throw std::runtime_error("Cannot create LMDB test directory");
        path = std::filesystem::absolute(directory);
    }

    ~Directory()
    {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
    }
};

void require(bool condition, char const *message)
{
    if(!condition) throw std::runtime_error(message);
}

void configure(notojs::Folder &folder, std::filesystem::path const &path)
{
    notojs::detail::Config cfg;
    cfg.put("folder.path", path.string());
    notojs::Config::configure(cfg, folder);
}

void insert(DB db, char const *name, char const *key)
{
    auto [tx, table] = db.open(DB::RW, DB::USR, name);
    lmdb::val k{key}, v{"value"};
    table.put(tx, k, v);
    tx.commit();
}

auto count(DB db, char const *name)
{
    auto [tx, table] = db.open(DB::RT, DB::USR, name);
    return table.stat(tx).ms_entries;
}

void missing(DB db, char const *name)
{
    for(auto mode : {DB::RT, DB::WT})
    {
        try {
            db.open(mode, DB::USR, name);
        } catch(lmdb::not_found_error const &) {
            continue;
        }
        throw std::runtime_error("Missing database opened without creation");
    }
}

void snapshots(DB db)
{
    insert(db, "snapshot", "first");
    auto [tx, table] = db.open(DB::RT, DB::USR, "snapshot");
    auto reader = std::async(std::launch::async, count, db, "snapshot");
    auto writer = std::async(std::launch::async, insert, db, "snapshot", "second");
    auto read = reader.wait_for(3s);
    auto written = writer.wait_for(3s);
    auto entries = table.stat(tx).ms_entries;
    tx.abort();
    require(read == std::future_status::ready, "Cached reader blocked behind reader");
    require(written == std::future_status::ready, "Cached writer blocked behind reader");
    writer.get();
    auto result = reader.get();
    require(result == 1 || result == 2, "Invalid concurrent snapshot");
    require(entries == 1 && count(db, "snapshot") == 2, "Reader lost snapshot isolation");
}

void cold_open(DB db)
{
    std::promise<void> start;
    auto gate = start.get_future().share();
    std::vector<std::future<void>> workers;
    for(int i = 0; i < 8; ++i)
        workers.emplace_back(std::async(std::launch::async, [db, gate, i] {
            gate.wait();
            auto [tx, tables] = db.open(DB::RO, DB::USR, std::vector<std::string>{"cold", "other"});
            require(tables[0].stat(tx).ms_entries <= 8, "Unexpected cold database contents");
            require(tables[1].stat(tx).ms_entries == 0, "Incorrect second handle");
            tx.abort();
            insert(db, "cold", std::to_string(i).c_str());
        }));
    start.set_value();
    for(auto &worker : workers) worker.get();
    require(count(db, "cold") == 8, "Concurrent writes lost data");
}

void exclusive_drop(DB db)
{
    insert(db, "exclusive", "first");
    auto [tx, table] = db.open(DB::RT, DB::USR, "exclusive");
    std::promise<void> started;
    auto ready = started.get_future();
    auto drop = std::async(std::launch::async, [&] {
        started.set_value();
        auto [write, handle] = db.open(DB::WT, DB::USR, "exclusive", true);
        write.drop(handle);
        write.commit();
    });
    ready.wait();
    auto status = drop.wait_for(150ms);
    tx.abort();
    drop.get();
    require(status == std::future_status::timeout, "Drop bypassed active reader");
    missing(db, "exclusive");
    insert(db, "exclusive", "second");
    require(count(db, "exclusive") == 1, "Local recreation failed");
}

void rollback(DB db)
{
    std::vector<std::string> names{"rollback", "rollback2"};
    {
        auto [tx, tables] = db.open(DB::RW, DB::USR, names);
        bool rejected = false;
        try {
            db.open(DB::RT, DB::USR, names);
        } catch(std::runtime_error const &e) {
            rejected = std::string_view(e.what()) == "Nested LMDB transaction";
        }
        require(rejected, "Nested transaction accepted");
    }
    for(auto const &name : names) missing(db, name.c_str());
    insert(db, "rollback", "first");
    auto [tx, table] = db.open(DB::WT, DB::USR, "rollback", true);
    tx.drop(table);
    tx.abort();
    require(count(db, "rollback") == 1, "Aborted drop lost data");
}

void remote_drop(char const *program, std::filesystem::path const &path, DB db)
{
    insert(db, "remote", "first");
    insert(db, "recreated", "first");
    insert(db, "recreated", "second");
    auto pid = fork();
    require(pid >= 0, "Cannot fork LMDB helper");
    if(!pid) {
        execlp(program, program, "--kernel", path.c_str(), static_cast<char *>(nullptr));
        _exit(127);
    }
    int status{};
    require(waitpid(pid, &status, 0) == pid && WIFEXITED(status) && WEXITSTATUS(status) == 0,
            "LMDB helper failed during drop, recreation or shutdown");
    missing(db, "remote");
    auto [tx, table] = db.open(DB::RO, DB::USR, "remote");
    require(table.stat(tx).ms_entries == 0, "Remote deletion left stale data");
    tx.abort();
    require(count(db, "recreated") == 1, "Remote recreation left stale handle");
}

}

int kernel(char const *path)
try {
    static notojs::Folder child;
    configure(child, path);
    DB db(child.env());
    auto [tx, tables] = db.open(DB::WT, DB::USR, std::vector<std::string>{"remote", "recreated"}, true);
    for(auto &table : tables) tx.drop(table);
    tx.commit();
    insert(db, "recreated", "new");
    return 0;
} catch(std::exception const &e) {
    std::cerr << e.what() << '\n';
    return 1;
}

BOOST_AUTO_TEST_SUITE(LMDB, * boost::unit_test::timeout(30))

struct Environment : Directory
{
    notojs::Folder folder;

    Environment() { configure(folder, path); }
};

BOOST_FIXTURE_TEST_CASE(ConcurrentSnapshots, Environment)
{
    snapshots(DB(folder.env()));
}

BOOST_FIXTURE_TEST_CASE(ConcurrentCacheMisses, Environment)
{
    cold_open(DB(folder.env()));
}

BOOST_FIXTURE_TEST_CASE(ExclusiveDrop, Environment)
{
    exclusive_drop(DB(folder.env()));
}

BOOST_FIXTURE_TEST_CASE(TransactionRollback, Environment)
{
    rollback(DB(folder.env()));
}

BOOST_FIXTURE_TEST_CASE(CrossProcessDrop, Environment)
{
    remote_drop(boost::unit_test::framework::master_test_suite().argv[0], path, DB(folder.env()));
}

BOOST_FIXTURE_TEST_CASE(ReopenEnvironment, Directory)
{
    {
        notojs::Folder folder;
        configure(folder, path);
        insert(DB(folder.env()), "persistent", "first");
    }
    notojs::Folder folder;
    configure(folder, path);
    BOOST_TEST(count(DB(folder.env()), "persistent") == 1u);
}

BOOST_AUTO_TEST_SUITE_END()
