/*
 * Copyright (c) 2026 wei <zhouwei008@gmail.com>
 * Released under the Apache 2.0 Licence
 */
#include <gtest/gtest.h>
#include <server_http.hpp>
#include <notification_manager.h>
#include <future>
#include <thread>

using HttpServer = SimpleWeb::Server<SimpleWeb::HTTP>;

// Exercise the real ManagementClient response handling: a category can disappear
// between queueing a reconfiguration and loading its extra delivery channels.
TEST(NotificationManager, DeletedDeliveryCategoryDoesNotEscape)
{
    // NotificationManager is a process-wide singleton; isolate it like the existing tests.
    EXPECT_EXIT({
    {

    HttpServer server;
    server.config.address = "127.0.0.1";
    server.config.port = 0;
    server.resource["^/fledge/service/category/deleted/children$"]["GET"] =
        [](std::shared_ptr<HttpServer::Response> response,
           std::shared_ptr<HttpServer::Request>) {
            response->write(SimpleWeb::StatusCode::client_error_not_found,
                            "404: No such deleted category exist");
        };
    server.resource["^/fledge/service/category/next/children$"]["GET"] =
        [](std::shared_ptr<HttpServer::Response> response,
           std::shared_ptr<HttpServer::Request>) {
            response->write("{\"categories\": []}");
        };
    std::promise<unsigned short> port;
    auto ready = port.get_future();
    std::thread worker([&]() { server.start([&](unsigned short bound) { port.set_value(bound); }); });
    ManagementClient client("127.0.0.1", ready.get());
    NotificationManager manager("test", &client, NULL);
    ConfigCategory deleted("deleted", "{}");
    ConfigCategory next("next", "{}");
    // Always stop/join the server, including on the original throwing code.
    try
    {
        EXPECT_FALSE(manager.setupDeliveryExtra("deleted", deleted));
        EXPECT_TRUE(manager.setupDeliveryExtra("next", next));
    }
    catch (std::exception* ex)
    {
        delete ex;
        ADD_FAILURE() << "Deleted category exception escaped extra-delivery setup";
    }
    catch (...)
    {
        ADD_FAILURE() << "Unexpected exception escaped extra-delivery setup";
    }
    server.stop();
    worker.join();

    }
    std::exit(::testing::Test::HasFailure() ? 1 : 0);
    }, ::testing::ExitedWithCode(0), "");
}

TEST(NotificationManager, DeleteWaitsForConfigurationAndRecordsDeletion)
{
    // NotificationManager is a process-wide singleton; isolate it like the existing tests.
    EXPECT_EXIT({
    {

    ManagementClient client("127.0.0.1", 0);
    NotificationManager manager("test", &client, NULL);
    NOTIFICATION_TYPE type{};
    type.type = E_NOTIFICATION_TYPE::Toggled;
    manager.getInstances()["deleted"] = new NotificationInstance(
        "deleted", false, type, NULL, NULL);
    std::promise<void> started;
    std::future<bool> removed;
    {
        std::lock_guard<std::recursive_mutex> guard(manager.configurationMutex());
        removed = std::async(std::launch::async, [&]() {
            started.set_value();
            return manager.APIdeleteInstance("deleted");
        });
        started.get_future().wait();
        EXPECT_EQ(std::future_status::timeout,
                  removed.wait_for(std::chrono::milliseconds(30)));
        EXPECT_FALSE(manager.wasDeleted("deleted"));
    }
    EXPECT_TRUE(removed.get());
    {
        std::lock_guard<std::recursive_mutex> guard(manager.configurationMutex());
        EXPECT_TRUE(manager.wasDeleted("deleted"));
        manager.collectZombies();
        EXPECT_EQ(nullptr, manager.getNotificationInstance("deleted"));
        // Stale queued events must remain suppressed after zombie collection.
        EXPECT_TRUE(manager.wasDeleted("deleted"));
    }

    }
    std::exit(::testing::Test::HasFailure() ? 1 : 0);
    }, ::testing::ExitedWithCode(0), "");
}
