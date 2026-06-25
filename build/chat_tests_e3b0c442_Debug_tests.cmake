add_test([=[UserServiceTests.RegistersUserWithHashedPassword]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=UserServiceTests.RegistersUserWithHashedPassword]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[UserServiceTests.RegistersUserWithHashedPassword]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\UserServiceTests.cpp:20]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[UserServiceTests.RejectsDuplicateRegistration]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=UserServiceTests.RejectsDuplicateRegistration]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[UserServiceTests.RejectsDuplicateRegistration]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\UserServiceTests.cpp:37]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[UserServiceTests.ValidatesPassword]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=UserServiceTests.ValidatesPassword]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[UserServiceTests.ValidatesPassword]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\UserServiceTests.cpp:47]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[UserServiceTests.LoginLogoutTracksOnlineStatus]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=UserServiceTests.LoginLogoutTracksOnlineStatus]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[UserServiceTests.LoginLogoutTracksOnlineStatus]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\UserServiceTests.cpp:59]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[SessionManagerTests.LoginAndLogoutTracksOnlineUsers]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=SessionManagerTests.LoginAndLogoutTracksOnlineUsers]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[SessionManagerTests.LoginAndLogoutTracksOnlineUsers]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\SessionManagerTests.cpp:22]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[SessionManagerTests.PreventsDuplicateLogin]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=SessionManagerTests.PreventsDuplicateLogin]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[SessionManagerTests.PreventsDuplicateLogin]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\SessionManagerTests.cpp:37]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[DirectMessagingTests.DeliversDirectMessageToOnlineUser]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=DirectMessagingTests.DeliversDirectMessageToOnlineUser]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[DirectMessagingTests.DeliversDirectMessageToOnlineUser]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\DirectMessagingTests.cpp:28]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[DirectMessagingTests.QueuesAndDeliversMessageForOfflineUser]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=DirectMessagingTests.QueuesAndDeliversMessageForOfflineUser]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[DirectMessagingTests.QueuesAndDeliversMessageForOfflineUser]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\DirectMessagingTests.cpp:50]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
add_test([=[DirectMessagingTests.RejectsInvalidDirectMessageUsage]=]  [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build/Debug/chat_tests.exe]==] [==[--gtest_filter=DirectMessagingTests.RejectsInvalidDirectMessageUsage]==] --gtest_also_run_disabled_tests)
set_tests_properties([=[DirectMessagingTests.RejectsInvalidDirectMessageUsage]=]
  PROPERTIES
    
    DEF_SOURCE_LINE [==[C:\Users\Angad Ram\OneDrive\Documents\Chat Server\tests\DirectMessagingTests.cpp:74]==]
    WORKING_DIRECTORY [==[C:/Users/Angad Ram/OneDrive/Documents/Chat Server/build]==]
    SKIP_REGULAR_EXPRESSION [==[\[  SKIPPED \]]==]
    
)
set(chat_tests_TESTS [==[UserServiceTests.RegistersUserWithHashedPassword]==] [==[UserServiceTests.RejectsDuplicateRegistration]==] [==[UserServiceTests.ValidatesPassword]==] [==[UserServiceTests.LoginLogoutTracksOnlineStatus]==] [==[SessionManagerTests.LoginAndLogoutTracksOnlineUsers]==] [==[SessionManagerTests.PreventsDuplicateLogin]==] [==[DirectMessagingTests.DeliversDirectMessageToOnlineUser]==] [==[DirectMessagingTests.QueuesAndDeliversMessageForOfflineUser]==] [==[DirectMessagingTests.RejectsInvalidDirectMessageUsage]==])
