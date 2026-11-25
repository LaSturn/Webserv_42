NAME        = webserv
CXX         = c++
CXXFLAGS    = -Wall -Wextra -Werror -std=c++98

SRC_DIR     = src
INC_DIR     = include

SRCS        = $(shell find $(SRC_DIR) -name '*.cpp')
OBJS        = $(SRCS:.cpp=.o)
HEADERS     = $(shell find $(INC_DIR) -name '*.hpp')
INCLUDES    = $(addprefix -I, $(shell find $(INC_DIR) -type d))

all: $(NAME)

$(NAME): $(OBJS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -o $(NAME) $(OBJS)

%.o: %.cpp $(HEADERS)
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

clean:
	rm -f $(OBJS)

fclean: clean
	rm -f $(NAME)

re: fclean all

.PHONY: all clean fclean re